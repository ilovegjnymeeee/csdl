[CmdletBinding()]
param(
    [string]$MySqlHome = $env:MYSQL_HOME
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($MySqlHome)) {
    $MySqlHome = 'C:\Program Files\MySQL\MySQL Server 8.4'
}

$exe = Join-Path $PSScriptRoot 'build\btl_app.exe'
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw 'Build output not found. Run .\Build-Windows.ps1 first.'
}
$config = Join-Path $PSScriptRoot 'db.cnf'
if (-not (Test-Path -LiteralPath $config -PathType Leaf)) {
    throw 'db.cnf not found. Copy db.cnf.example to db.cnf and edit it locally.'
}
$mysqlBin = Join-Path $MySqlHome 'bin'
$mysqlLib = Join-Path $MySqlHome 'lib'
$env:PATH = "$mysqlBin;$mysqlLib;$env:PATH"
& $exe $config
exit $LASTEXITCODE
