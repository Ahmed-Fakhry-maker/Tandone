# Daylight

A lightweight, offline task manager for Windows. A warm, quiet interface for getting the next thing done.

## Run

Open `dist/Daylight/Daylight.exe`, or extract `dist/Daylight-Windows.zip` and open `Daylight.exe`. No browser, account, downloaded runtime, or administrator access is required. Windows 10 version 1607 or later, or Windows 11, is required. The included build is x86 and runs on x86/x64 Windows.

Tasks are saved automatically to `%LOCALAPPDATA%\Daylight\tasks.db`. The About & shortcuts button shows the exact data folder. Close Daylight before copying `tasks.db` as a backup. Keep Windows updated: the app uses Windows' maintained SQLite component.

### Run from a USB flash drive

Extract **`dist/Daylight-Portable-Windows.zip`** to a folder on your flash drive and open `Daylight.exe`. Or copy the entire `dist/Daylight-Portable` folder to the drive. No installation or manual setup is needed. This edition includes `daylight.portable`, which makes the app save tasks in `data/tasks.db` beside the executable.

Keep `Daylight.exe`, `daylight.portable`, and the entire `data` folder together when moving between computers; changing the drive letter is fine. The drive must be writable. **Close Daylight before copying the folder or safely ejecting the drive.** Reminders work while the app is running on the current computer.

To bring existing tasks with you, close Daylight, create the portable folder's `data` subfolder, and copy your existing `%LOCALAPPDATA%\Daylight\tasks.db` into it before first launch. Do not overwrite a portable database containing tasks you want to keep. To update the portable app, replace `Daylight.exe` while it is closed and keep `data/` and `daylight.portable`.

The normal `Daylight-Windows.zip` continues to use LocalAppData. You can also enable portable storage manually by creating an empty `daylight.portable` beside its executable **before launching it**. Neither release ZIP includes a database or test data.

An explicit folder overrides both defaults:

```powershell
& .\Daylight.exe --data-dir 'D:\My Tasks'
```

The parent folder must already exist; Daylight creates the final folder if necessary. Changing the data folder opens a separate task database; it does not migrate existing tasks.

## Use

- Type a task and press Enter. Names can contain up to 240 UTF-16 code units.
- Click the checkbox or use Complete/Reopen. Star a task to mark it important.
- Select a task and choose Edit, or double-click its title. Save with Enter or cancel with Escape.
- Set an optional task date using its checkbox and calendar, then choose a time (24-hour hours and minutes). Add or edit a task to save its schedule; clear the date checkbox to remove it.
- Choose No reminder, At task time, or 5/15/30 minutes, 1 hour, or 1 day before. Reminders show a native dialog and sound while Daylight is open, including minimized. Keep the app running to receive them on time; there is no background service or notification after exit. Missed reminders for unfinished tasks appear when Daylight next opens, one at a time. Dismiss with OK; the task stays unfinished. Delivered reminders are saved and do not repeat unless you change the schedule.
- Task rows show their date, time, and reminder setting. Times use the Windows local time zone, are stored as UTC instants, and display in the current Windows time zone. Local times skipped by a daylight-saving change are rejected; repeated times use Windows' conversion choice. A reminder time already in the past appears shortly after saving.
- Search matches literal text. `%`, `_`, quotes, HTML, Arabic, and emoji are treated as text. ASCII search is case insensitive; non-ASCII case folding is not provided by the Windows SQLite build.
- Important contains unfinished starred tasks. Completed contains finished tasks. All tasks includes both.
- Delete offers one-step Undo. Undo is available for the most recent successful task change in the current session; it is not retained after closing the app.
- Lists larger than 128 tasks have Previous/Next page controls. Database reads, native controls, and accessibility objects remain bounded. Sidebar totals are shortened to thousands where necessary; accessible names and the main count retain the full number.
- Adding from a filtered or searched view opens All tasks and selects the new task so it is visible.

| Shortcut | Action |
| --- | --- |
| Ctrl+N | Start a new task |
| Ctrl+F | Focus search |
| F2 / Enter on a selected task | Edit |
| Space on a selected task | Complete or reopen |
| Ctrl+S on a selected task | Toggle important |
| Delete on a selected task | Delete |
| Ctrl+Z outside text fields | Undo the last task change |
| Escape | Cancel editing, or clear search |
| Ctrl+Left / Ctrl+Right in the task list | Previous / next page |

Text fields retain their standard Windows text undo behavior. Tab and Shift+Tab navigate the native controls.

## Build and test

The checked build was produced with MinGW GCC 6.3.0 on Windows 10. A MinGW-w64 toolchain with `g++` and `windres` on PATH is recommended for ongoing development. No packages are downloaded by the build.

```powershell
.\build.ps1 -Test -Package
```

This compiles an optimized, statically linked executable, runs the core tests against real Windows SQLite, and creates both the regular and USB portable release ZIPs. Build/test failures stop packaging. Packaging lists files explicitly and never bundles an existing data folder. Python is only needed for development tools, including icon generation, benchmark seeding, and the portable smoke check:

```powershell
python tools/verify-portable.py
```

The smoke check extracts the portable ZIP into disposable folders under `build/`, starts the packaged executable with an unrelated working directory, then checks database creation beside the executable and task persistence after relocating the whole folder. Its test tasks stay in disposable portable databases.

CMake is also configured for Windows toolchains:

```powershell
cmake -S . -B build/cmake
cmake --build build/cmake --config Release
ctest --test-dir build/cmake -C Release --output-on-failure
```

The CMake path and other compilers are provided for development and have not been verified in this environment.

Task databases upgrade automatically to schema version 2, preserving existing tasks. Older Daylight versions cannot open an upgraded database.

## Memory verification

The acceptance limit is **50,000,000 bytes of total process working set**, including the operating system's recorded lifetime peak. It is not the smaller private-working-set number shown by some Task Manager views. The app launches no helper processes.

To repeat the large-data check, use only the disposable development executable:

1. Create `build/daylight.portable`, launch `build/Daylight.exe` once, then close it.
2. Run `python tools/seed-benchmark.py` to add 10,000 clearly marked synthetic tasks to `build/data/tasks.db`.
3. Launch `build/Daylight.exe` again and run:

```powershell
$appProcess = Get-Process -Name Daylight
.\tools/measure-memory.ps1 -ProcessId $appProcess.Id -Seconds 180
```

While it runs, exercise paging, search, filters, task actions, window resizing, and accessibility inspection. The report includes the executable hash, sample count, private committed bytes, and the lifetime peak, so startup peaks are included even if sampling starts later. It fails when the process exceeds 50 MB. Benchmark data and reports remain under ignored `build/` and are never packaged.

See [verification results](docs/VERIFICATION.md) for the checked workload and limits. Memory is measured rather than guaranteed for every Windows build, display configuration, and future feature.

## Project layout

See [architecture](docs/ARCHITECTURE.md), [product requirements](PRODUCT.md), and [visual system](DESIGN.md). The original `To Do.html` is retained as a historical prototype; the executable does not load it or depend on Bootstrap.
