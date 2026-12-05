$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force -Path build/calendar-memory/data | Out-Null
    $sources = @('src/infrastructure/sqlite_repository.cpp','src/application/calendar_sync_service.cpp','src/infrastructure/google_calendar_gateway.cpp','src/platform/google_http.cpp','src/platform/google_oauth_callback.cpp','src/presentation/window.cpp','src/presentation/message_dialog.cpp','src/presentation/stopwatch_window.cpp','src/presentation/calendar_window.cpp')
    $common = @('-std=c++14','-O2','-s','-Wall','-Wextra','-Wpedantic','-DUNICODE','-D_UNICODE','-DNOMINMAX','-D_WIN32_WINNT=0x0601','-D_WIN32_IE=0x0600','-static','-static-libgcc','-static-libstdc++')
    & windres -I resources resources/app.rc -O coff -o build/calendar-memory/resources.o
    if ($LASTEXITCODE -ne 0) { throw 'Fixture resource compilation failed.' }
    & g++ @common -mwindows tests/calendar_memory_fixture.cpp @sources build/calendar-memory/resources.o -o build/calendar-memory/Tandone.exe -lcomctl32 -lcomdlg32 -lgdiplus -lgdi32 -luser32 -lshell32 -lole32 -luuid -luxtheme -ladvapi32 -lws2_32
    if ($LASTEXITCODE -ne 0) { throw 'Fixture compilation failed.' }
    @'
from pathlib import Path
import sqlite3, time
path=Path('build/calendar-memory/data/tasks.db')
if path.exists():
    raise SystemExit('Fixture database already exists. Use the existing fixture or choose a fresh build folder; no database is overwritten.')
with sqlite3.connect(path) as db:
    db.execute('CREATE TABLE tasks(id INTEGER PRIMARY KEY AUTOINCREMENT,title TEXT NOT NULL,completed INTEGER NOT NULL DEFAULT 0,starred INTEGER NOT NULL DEFAULT 0,created_at INTEGER NOT NULL,updated_at INTEGER NOT NULL,due_at INTEGER NOT NULL DEFAULT 0,reminder_minutes INTEGER NOT NULL DEFAULT -1,reminder_delivered_at INTEGER NOT NULL DEFAULT 0)')
    db.execute('CREATE INDEX tasks_order ON tasks(completed,starred DESC,id DESC)')
    db.execute('CREATE INDEX tasks_reminders ON tasks(due_at-reminder_minutes*60,id) WHERE completed=0 AND due_at>0 AND reminder_minutes>=0 AND reminder_delivered_at=0')
    now=int(time.time())
    db.executemany('INSERT INTO tasks(title,starred,created_at,updated_at,due_at,reminder_minutes) VALUES(?,?,?,?,?,?)',((f'[Calendar memory fixture] task {i} / \u0645\u0647\u0627\u0645 \U0001f331',i%7==0,now,now,now+86400+i,15) for i in range(10000)))
    db.execute('PRAGMA user_version=2')
print('Prepared 10,000 synthetic scheduled tasks; no real account or task content will be sent.')
'@ | python -
    if ($LASTEXITCODE -ne 0) { throw 'Fixture seed failed.' }
    Write-Output 'Fixture: build/calendar-memory/Tandone.exe (not a release build).'
} finally { Pop-Location }
