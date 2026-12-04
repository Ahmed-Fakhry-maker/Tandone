param([switch]$Test, [switch]$Package)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path 'build' | Out-Null
    if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) { throw 'Install a MinGW-w64 C++ toolchain and add g++, gcc, and windres to PATH.' }
    & windres -I resources resources/app.rc -O coff -o build/resources.o
    if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed.' }
    $common = @('-std=c++14', '-O2', '-s', '-Wall', '-Wextra', '-Wpedantic', '-DUNICODE', '-D_UNICODE', '-DNOMINMAX', '-D_WIN32_WINNT=0x0601', '-D_WIN32_IE=0x0600', '-static', '-static-libgcc', '-static-libstdc++')
    & g++ @common -mwindows src/main.cpp src/infrastructure/sqlite_repository.cpp src/presentation/window.cpp build/resources.o -o build/Daylight.exe -lcomctl32 -lgdiplus -lgdi32 -luser32 -lshell32 -lole32 -luuid
    if ($LASTEXITCODE -ne 0) { throw 'Application compilation failed.' }
    Write-Output ('Built: ' + (Join-Path $PSScriptRoot 'build/Daylight.exe'))
    if ($Test) {
        & g++ @common tests/core_tests.cpp src/infrastructure/sqlite_repository.cpp -o build/core_tests.exe -lshell32
        if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
        & ./build/core_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Core tests failed.' }
    }
    if ($Package) {
        New-Item -ItemType Directory -Force -Path 'dist/Daylight' | Out-Null
        Copy-Item -LiteralPath 'build/Daylight.exe' -Destination 'dist/Daylight/Daylight.exe' -Force
        Copy-Item -LiteralPath 'resources/QUICKSTART.txt' -Destination 'dist/Daylight/README.txt' -Force
        Compress-Archive -LiteralPath 'dist/Daylight/Daylight.exe','dist/Daylight/README.txt' -DestinationPath 'dist/Daylight-Windows.zip' -Force
        Write-Output ('Packaged: ' + (Join-Path $PSScriptRoot 'dist/Daylight-Windows.zip'))
        New-Item -ItemType Directory -Force -Path 'dist/Daylight-Portable' | Out-Null
        Copy-Item -LiteralPath 'build/Daylight.exe' -Destination 'dist/Daylight-Portable/Daylight.exe' -Force
        Copy-Item -LiteralPath 'resources/QUICKSTART.txt' -Destination 'dist/Daylight-Portable/README.txt' -Force
        [System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'dist/Daylight-Portable/daylight.portable'), [byte[]]@())
        # List release files explicitly: never include an existing data folder.
        Compress-Archive -LiteralPath 'dist/Daylight-Portable/Daylight.exe','dist/Daylight-Portable/README.txt','dist/Daylight-Portable/daylight.portable' -DestinationPath 'dist/Daylight-Portable-Windows.zip' -Force
        Write-Output ('Packaged: ' + (Join-Path $PSScriptRoot 'dist/Daylight-Portable-Windows.zip'))
    }
} finally { Pop-Location }
