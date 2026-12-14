param([string]$Compiler = 'clang++')
$ErrorActionPreference = 'Stop'
$out = New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build')
& $Compiler -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows -static `
    (Join-Path $PSScriptRoot 'main.cpp') (Join-Path $PSScriptRoot 'bmp.cpp') `
    -lwindowscodecs -lole32 -luuid -lcomdlg32 -lgdi32 -luser32 -lshell32 `
    -o (Join-Path $out.FullName 'BmpViewer.exe')
if ($LASTEXITCODE -ne 0) { throw "Compiler failed with code $LASTEXITCODE" }
