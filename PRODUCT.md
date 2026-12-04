# Daylight

A small, offline Windows task manager. The primary interaction is capturing a task quickly, then finding and finishing it without distraction.

## Requirements

- A real desktop executable for Windows 10/11.
- A 50,000,000-byte total working-set ceiling in the documented reference workload; verify release builds, including startup and interaction peaks.
- Persistent local tasks, editing, completion, important tasks, literal search, filters, and one-step undo.
- Optional task dates/times and per-task reminders at the task time or with a chosen lead time. Persist schedules and delivery state; suppress reminders for completed/deleted tasks and catch missed reminders on next launch.
- Modular code so future features do not couple storage, business rules, and drawing.
- No account, network requests, browser engine, or runtime installer.
- A ready-to-run USB portable ZIP that keeps tasks beside the executable and survives folder or drive-letter changes. Close the app before moving its folder or ejecting the drive.

## Scope

Windows first. The original HTML prototype is retained as a historical reference. Reminders use a native dialog while the app is open, including minimized; no background service or reminders after exit. No cloud sync, telemetry, or startup registration. Future features must be measured against the memory budget.
