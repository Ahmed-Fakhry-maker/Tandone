param([switch]$Test, [switch]$Package)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path 'build' | Out-Null
    if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) { throw 'Install a MinGW-w64 C++ toolchain and add g++, gcc, and windres to PATH.' }
    & windres -I resources resources/app.rc -O coff -o build/resources.o
    if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed.' }
    $common = @('-std=c++14', '-O2', '-s', '-Wall', '-Wextra', '-Wpedantic', '-DUNICODE', '-D_UNICODE', '-DNOMINMAX', '-D_WIN32_WINNT=0x0601', '-D_WIN32_IE=0x0600', '-static', '-static-libgcc', '-static-libstdc++')
    $calendarSources = @('src/application/calendar_sync_service.cpp', 'src/infrastructure/google_calendar_gateway.cpp', 'src/platform/google_http.cpp', 'src/platform/google_oauth_callback.cpp')
    & g++ @common -mwindows src/main.cpp src/infrastructure/sqlite_repository.cpp src/presentation/window.cpp src/presentation/message_dialog.cpp src/presentation/stopwatch_window.cpp src/presentation/calendar_window.cpp src/presentation/local_calendar_window.cpp src/presentation/prayer_window.cpp src/platform/prayer_location.cpp src/presentation/power_window.cpp src/platform/power_control.cpp src/platform/google_time.cpp @calendarSources build/resources.o -o build/Tandone.exe -lcomctl32 -lcomdlg32 -lgdiplus -lgdi32 -luser32 -lshell32 -lole32 -luuid -luxtheme -ladvapi32 -lws2_32 -lwinmm
    if ($LASTEXITCODE -ne 0) { throw 'Application compilation failed.' }
    Write-Output ('Built: ' + (Join-Path $PSScriptRoot 'build/Tandone.exe'))
    if ($Test) {
        & g++ @common tests/responsive_layout_tests.cpp -o build/responsive_layout_tests.exe -lcomctl32 -luser32 -lgdi32
        if ($LASTEXITCODE -ne 0) { throw 'Responsive layout test compilation failed.' }
        & ./build/responsive_layout_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Responsive layout tests failed.' }
        $windowTestSources = @('src/presentation/calendar_window.cpp', 'src/presentation/local_calendar_window.cpp', 'src/presentation/stopwatch_window.cpp', 'src/presentation/prayer_window.cpp', 'src/presentation/power_window.cpp', 'src/presentation/message_dialog.cpp', 'src/application/calendar_sync_service.cpp', 'src/infrastructure/sqlite_repository.cpp', 'src/platform/prayer_location.cpp', 'src/platform/power_control.cpp', 'src/platform/google_time.cpp', 'src/platform/google_http.cpp')
        & g++ @common tests/window_layout_tests.cpp @windowTestSources build/resources.o -o build/window_layout_tests.exe -lcomctl32 -lcomdlg32 -lgdiplus -lgdi32 -luser32 -lshell32 -lole32 -luuid -luxtheme -ladvapi32 -lws2_32 -lwinmm
        if ($LASTEXITCODE -ne 0) { throw 'Window layout test compilation failed.' }
        & ./build/window_layout_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Window layout tests failed.' }
        & g++ @common tests/prayer_background_tests.cpp src/presentation/window.cpp @windowTestSources build/resources.o -o build/prayer_background_tests.exe -lcomctl32 -lcomdlg32 -lgdiplus -lgdi32 -luser32 -lshell32 -lole32 -luuid -luxtheme -ladvapi32 -lws2_32 -lwinmm
        if ($LASTEXITCODE -ne 0) { throw 'Prayer background test compilation failed.' }
        & ./build/prayer_background_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Prayer background tests failed.' }
        & g++ @common tests/prayer_tests.cpp src/platform/prayer_location.cpp build/resources.o -o build/prayer_tests.exe -ladvapi32 -lole32 -luuid -lshell32
        if ($LASTEXITCODE -ne 0) { throw 'Prayer time test compilation failed.' }
        & ./build/prayer_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Prayer time tests failed.' }
        & g++ @common tests/civil_calendar_tests.cpp -o build/civil_calendar_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Civil calendar test compilation failed.' }
        & ./tools/generate-umm-al-qura.ps1
        & ./build/civil_calendar_tests.exe build/ummalqura-reference.csv
        if ($LASTEXITCODE -ne 0) { throw 'Civil calendar tests failed.' }
        & g++ @common tests/clock_tests.cpp src/platform/google_time.cpp src/platform/google_http.cpp -o build/clock_tests.exe -ladvapi32 -lws2_32 -lshell32 -lole32
        if ($LASTEXITCODE -ne 0) { throw 'Clock test compilation failed.' }
        & ./build/clock_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Clock tests failed.' }
        & g++ @common tests/core_tests.cpp src/infrastructure/sqlite_repository.cpp -o build/core_tests.exe -lshell32
        if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
        & ./build/core_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Core tests failed.' }
        & g++ @common tests/calendar_tests.cpp src/infrastructure/sqlite_repository.cpp @calendarSources -o build/calendar_tests.exe -lshell32 -ladvapi32 -lws2_32
        if ($LASTEXITCODE -ne 0) { throw 'Calendar test compilation failed.' }
        & ./build/calendar_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Calendar tests failed.' }
        & g++ @common tests/power_tests.cpp -o build/power_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Power schedule test compilation failed.' }
        & ./build/power_tests.exe
        if ($LASTEXITCODE -ne 0) { throw 'Power schedule tests failed.' }
    }
    if ($Package) {
        New-Item -ItemType Directory -Force -Path 'dist/Tandone' | Out-Null
        Copy-Item -LiteralPath 'build/Tandone.exe' -Destination 'dist/Tandone/Tandone.exe' -Force
        Copy-Item -LiteralPath 'resources/QUICKSTART.txt' -Destination 'dist/Tandone/README.txt' -Force
        Copy-Item -LiteralPath 'docs/GOOGLE_CALENDAR_SETUP.md' -Destination 'dist/Tandone/GOOGLE_CALENDAR_SETUP.txt' -Force
        Copy-Item -LiteralPath 'resources/THIRD_PARTY_NOTICES.txt' -Destination 'dist/Tandone/THIRD_PARTY_NOTICES.txt' -Force
        Compress-Archive -LiteralPath 'dist/Tandone/Tandone.exe','dist/Tandone/README.txt','dist/Tandone/THIRD_PARTY_NOTICES.txt','dist/Tandone/GOOGLE_CALENDAR_SETUP.txt' -DestinationPath 'dist/Tandone-Windows.zip' -Force
        Write-Output ('Packaged: ' + (Join-Path $PSScriptRoot 'dist/Tandone-Windows.zip'))
        New-Item -ItemType Directory -Force -Path 'dist/Tandone-Portable' | Out-Null
        Copy-Item -LiteralPath 'build/Tandone.exe' -Destination 'dist/Tandone-Portable/Tandone.exe' -Force
        Copy-Item -LiteralPath 'resources/QUICKSTART.txt' -Destination 'dist/Tandone-Portable/README.txt' -Force
        Copy-Item -LiteralPath 'docs/GOOGLE_CALENDAR_SETUP.md' -Destination 'dist/Tandone-Portable/GOOGLE_CALENDAR_SETUP.txt' -Force
        Copy-Item -LiteralPath 'resources/THIRD_PARTY_NOTICES.txt' -Destination 'dist/Tandone-Portable/THIRD_PARTY_NOTICES.txt' -Force
        [System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'dist/Tandone-Portable/tandone.portable'), [byte[]]@())
        # List release files explicitly: never include an existing data folder.
        Compress-Archive -LiteralPath 'dist/Tandone-Portable/Tandone.exe','dist/Tandone-Portable/README.txt','dist/Tandone-Portable/THIRD_PARTY_NOTICES.txt','dist/Tandone-Portable/GOOGLE_CALENDAR_SETUP.txt','dist/Tandone-Portable/tandone.portable' -DestinationPath 'dist/Tandone-Portable-Windows.zip' -Force
        Write-Output ('Packaged: ' + (Join-Path $PSScriptRoot 'dist/Tandone-Portable-Windows.zip'))
    }
} finally { Pop-Location }
