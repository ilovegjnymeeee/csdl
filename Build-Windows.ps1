[CmdletBinding()]
param(
    [string]$MySqlHome = $env:MYSQL_HOME,
    [string]$W64DevKitHome = $env:W64DEVKIT_HOME
)

$ErrorActionPreference = 'Stop'

if ([string]::IsNullOrWhiteSpace($MySqlHome)) {
    $MySqlHome = 'C:\Program Files\MySQL\MySQL Server 8.4'
}
if ([string]::IsNullOrWhiteSpace($W64DevKitHome)) {
    $W64DevKitHome = 'C:\tools\w64devkit'
}

$gcc = Join-Path $W64DevKitHome 'bin\gcc.exe'
$gendef = Join-Path $W64DevKitHome 'bin\gendef.exe'
$dlltool = Join-Path $W64DevKitHome 'bin\dlltool.exe'
$mysqlInclude = Join-Path $MySqlHome 'include'
$mysqlDll = Join-Path $MySqlHome 'lib\libmysql.dll'
$srcDir = Join-Path $PSScriptRoot 'src'
$includeDir = Join-Path $PSScriptRoot 'include'
$buildDir = Join-Path $PSScriptRoot 'build'

foreach ($required in @($gcc, $gendef, $dlltool, (Join-Path $mysqlInclude 'mysql.h'), $mysqlDll)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required file not found: $required. Set MYSQL_HOME and W64DEVKIT_HOME if installed elsewhere."
    }
}
$sourceFiles = @(Get-ChildItem -LiteralPath $srcDir -Filter '*.c' -File -ErrorAction SilentlyContinue)
if ($sourceFiles.Count -eq 0) {
    $sampleSource = Join-Path $PSScriptRoot 'main.c'
    if (Test-Path -LiteralPath $sampleSource -PathType Leaf) {
        $sourceFiles = @(Get-Item -LiteralPath $sampleSource)
    }
}
if ($sourceFiles.Count -eq 0) {
    throw "No C source files found in src or at the project root."
}

New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
Copy-Item -LiteralPath $mysqlDll -Destination (Join-Path $buildDir 'libmysql.dll') -Force
Push-Location $buildDir
try {
    & $gendef '.\libmysql.dll'
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath '.\libmysql.def')) {
        throw 'gendef did not create libmysql.def.'
    }
    & $dlltool -m i386:x86-64 -d '.\libmysql.def' -D 'libmysql.dll' -l '.\libmysql.dll.a'
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath '.\libmysql.dll.a')) {
        throw 'dlltool did not create libmysql.dll.a.'
    }
} finally {
    Pop-Location
}

$gccArgs = @(
    '-std=c11', '-Wall', '-Wextra',
    '-I', $mysqlInclude,
    '-I', $includeDir
)
$gccArgs += $sourceFiles.FullName
$gccArgs += @(
    (Join-Path $buildDir 'libmysql.dll.a'),
    '-lws2_32', '-lsecur32',
    '-o', (Join-Path $buildDir 'btl_app.exe')
)
& $gcc @gccArgs
if ($LASTEXITCODE -ne 0) {
    throw "GCC failed with exit code $LASTEXITCODE."
}
Write-Host "Build succeeded: $(Join-Path $buildDir 'btl_app.exe')"
Write-Host 'Remove the build folder before creating the submission ZIP.'
