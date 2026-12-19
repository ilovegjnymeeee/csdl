param(
    [string]$MySqlDir = "D:\Apps\MySQL\mysql-8.4.11-winx64"
)

$ErrorActionPreference = "Stop"

$IncludeDir = Join-Path $MySqlDir "include"
$LibDir     = Join-Path $MySqlDir "lib"
$DllPath    = Join-Path $LibDir "libmysql.dll"

if (-not (Test-Path (Join-Path $IncludeDir "mysql.h"))) {
    throw "Khong tim thay mysql.h tai: $IncludeDir. Truyen -MySqlDir <duong_dan_mysql>."
}
if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) {
    throw "Khong tim thay gcc trong PATH."
}

$BuildDir = Join-Path $PSScriptRoot "build"
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$Sources = @(
    "src\main.c",
    "src\db.c",
    "src\timetable.c",
    "src\conflict.c",
    "src\plan.c",
    "src\prereq.c",
    "src\reports.c"
) | ForEach-Object { Join-Path $PSScriptRoot $_ }

$OutExe = Join-Path $BuildDir "tkb_cli.exe"
$IncProj = Join-Path $PSScriptRoot "include"

Write-Host "Dang bien dich tkb_cli.exe bang GCC..." -ForegroundColor Cyan
& gcc -std=c11 -Wall -Wextra -Wpedantic `
    "-I$IncProj" "-I$IncludeDir" `
    @Sources `
    "-L$LibDir" -lmysql `
    -o $OutExe

if ($LASTEXITCODE -ne 0) {
    throw "Bien dich that bai (exit code $LASTEXITCODE)."
}

if (Test-Path $DllPath) {
    Copy-Item $DllPath (Join-Path $BuildDir "libmysql.dll") -Force
}

Write-Host "Build thanh cong: $OutExe" -ForegroundColor Green
Write-Host "Chay chuong trinh: .\build\tkb_cli.exe db.cnf" -ForegroundColor Yellow
