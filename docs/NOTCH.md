# Tandone notch design plan

**Windows design proposal** · Capture a task from another app, start a focus session and see what's due without opening the full workspace. The notch sits at the top center of one display. When collapsed, it shows a count or live activity and keeps task titles private.

![Collapsed Tandone notch with five open tasks and an add button, alongside the expanded panel with quick entry, three tasks, Open workspace and Undo](notch-concept.png)

## One short interaction

Click **+**, type “Pick up coffee beans” and press **Enter**. After the local save succeeds, the count changes, the input clears and **Undo** becomes available. Press **Esc** to return to the previous window. The next time the notch opens, starring the errand moves it into the important group in both views.

| State | What appears | How it behaves |
| --- | --- | --- |
| Collapsed | Checkmark, **5 open**, divider and **+** | Clicking the count reveals tasks. Clicking **+** opens directly into the input. Hover only highlights the target. |
| Expanded | Header, quick entry, up to three open tasks, **Open workspace** and **Undo** | Click a circle to complete or a star to change importance. Keep the panel open for another action. The chevron, Esc or clicking elsewhere collapses it. |
| Empty | **All done** in the notch, input and a short message when open | Use “Add your first task” for a new list and “You're all caught up” for a cleared list. Keep Undo reachable after the last completion. |
| Save failed | Inline error next to the input, with the draft intact | Keep the last confirmed count. Allow correction or retry. If a write succeeded but refreshing failed, offer to reload the list without repeating the write. |

**Five open, three visible.** Count all unfinished tasks. Show starred tasks first, then newest first within each group, matching Tandone's existing order. A scheduled row gets a second line with local day and time. Preserve the exact timestamp, including seconds, and reminder details in the accessible description and full workspace. Keep titles on one line with ellipsis and expose the full text on focus or hover.

**Keep the workspace available.** Open workspace restores the current filter, search, page and draft. Detailed editing, reminder configuration, full search, completed history, calendars, stopwatch and power controls stay there. The notch has its own temporary input. Collapsing preserves its draft until saved, cleared or Tandone exits. A workspace edit must never be silently discarded by a notch action.

## Selected features

![Compact focus and deadline indicators above an expanded focus session and a quick capture preview with editable time and importance](notch-activities.png)

### 1. Dynamic Notch

Reserve the right side for **+** in every compact state. Clicking the left side opens the relevant activity. A **Tasks** action in the expanded activity returns to the list. Use a stable width for timer digits so the button stays still as seconds change.

| Activity | Compact display | Interaction |
| --- | --- | --- |
| Idle | **5 open** or **All done** | Open the list. Keep the resting state still. |
| Upcoming task | **Due in 5 min** | Briefly widen for three seconds as the next unfinished task enters its final five minutes. Open the due task on click, even if outside the preview. |
| Stopwatch | **Stopwatch 00:12:08** | Mirror the existing running stopwatch while its window is hidden. Click to restore its controls. |
| Focus or break | **Focus 16:40** or **Break 04:20** | Show progress along the outer edge. Click to pause, resume or skip in the expanded view. |
| Completion | Mint check and **Done** | After a successful write, show once for 900 ms, then return to the current activity. In the open list, show feedback on the row instead. |
| Power schedule | **Restart in 12 min** or **Shutdown 00:45** | Open the existing scheduler for details and cancellation. Never trigger a power action from the notch. |

**When activities overlap.** In the compact view, show the final power minute first, then the three-second due preview, completion feedback, focus or break, running stopwatch, scheduled power and finally the open count. Keep other active timers available in the expanded activity list. Suppress stale previews after sleep. A passive update never steals focus, reveals a title or replaces an open input. While typing, reserve one line for a final-minute power warning. Existing reminder dialogs retain their delivery rules.

**Data and motion.** Read the nearest upcoming task across all unfinished scheduled tasks, including those with no reminder. Use a bounded repository query ordered by due time and ID. Re-evaluate after edits, clock changes and resume. Show each preview once per task and due time during a session. Read elapsed and remaining times from their owning services. Update visible digits at most once a second and stop repainting when hidden. Use the same shape transition as the base notch.

### 2. Focus Mode

Choose **Start focus** from a task's context menu in either view. Show the task title and editable durations before starting. Default to **25 minutes of focus**, **5 minutes of rest** and a **15-minute long break after four completed sessions**. Allow each duration to be set in whole minutes from 1 to 120.

- **Run.** Show remaining time, cycle position and Pause or Resume plus Skip. The outline fills in seafoam during focus and amber during a break. Keep the phase label and numbers visible in high contrast or reduced motion. Collapsing the notch leaves the session running.
- **Finish.** At zero, show a single break prompt with **Start break** and **Skip break**. At break end, offer **Start next session**. Wait for a choice each time. Ending a session leaves the task open. Skipping a focus interval earns no completed session.
- **Handle interruptions.** Allow one focus timer alongside the independent stopwatch. Ask before replacing a running session. Pause on sleep, then offer Resume. If the task is completed or deleted, end the linked session without adding a second task change to Undo. Exiting ends any unfinished interval.
- **Daily progress.** Display completed sessions and their total focus minutes for the local day. Exclude pauses, breaks and skipped intervals. Credit the date on which each interval finishes. Persist only daily totals locally so they survive relaunch and portable use. Keep titles out of the statistics.

Use a monotonic clock for durations and local time for the day boundary. Test with an injected clock. Keep the timer in the application layer so collapsing, repainting or switching to capture cannot reset it. Store daily totals in a separate table through a versioned SQLite migration. Handle a failed statistics write without replaying the break alert or counting a retry twice.

### 3. Smart Quick Capture

Offer an optional, configurable **Ctrl+Alt+N** global shortcut while Tandone is running. Keep **Alt+Space** available for the Windows system menu. Register the shortcut only on opt-in. On conflict, show a shortcut picker and leave the in-app shortcut and **+** working. Opening capture temporarily works even when the resting notch is hidden. Return to the previous app after a successful global capture or Esc.

| Example input | Proposed title | Editable suggestions |
| --- | --- | --- |
| Meeting tomorrow at 3pm #important | Meeting | Tomorrow at 15:00, Important |
| اجتماع غدًا الساعة ٣ مساءً #مهم | اجتماع | Tomorrow at 15:00, Important |
| Pick up coffee beans | Pick up coffee beans | None |

1. **Parse locally.** Start with today and tomorrow, explicit Gregorian dates, 12- and 24-hour times, Arabic and Western digits, and the two importance tags above. Preserve mixed-direction text and the original draft. Run after a short typing pause and defer parsing during input composition.
2. **Review.** Show the proposed title and removable date/time and importance controls. Activate a suggestion to edit it. Removing a suggestion restores its words to the title. **Keep original text** saves the sentence literally. Ask for a missing date or time, conflicting dates or an unavailable local time before scheduling. Show the resolved date and time in the review controls. Never infer a reminder.
3. **Check duplicates.** Look for a matching unfinished title and due time across the full database with a bounded query. On a match offer **Open existing** or **Add anyway**. Treat a match as advice. Preserve the draft until the user decides.
4. **Save once.** Enter accepts the visible preview. Validate the final title and use the existing local-to-UTC conversion. Extend the add path to insert importance, title and schedule together. A single Undo must remove the new task. Notify calendar publishing once under its existing opt-in rules. Keep all parsing offline.

## Shape, color and movement

Use a flat top edge, two concave shoulders and generously rounded bottom corners. Keep the center fixed as the panel grows down and out. The landscape in the concept represents the user's wallpaper. Only the charcoal shape belongs to Tandone.

| Part | Size at 96 DPI | Detail |
| --- | --- | --- |
| Closed body | 160 × 42 idle, 200 × 44 for short activities | 11 px shoulders extend on each side. Bottom radius 19 px. Widen for long counts or timers. |
| Focus and capture | 388 × 306 starting size | Grow for review, conflict or error messages. Keep primary actions reachable on short screens. |
| Open body | 388 × 324 with three rows | 14 px shoulders, 28 px bottom corners. Shrink by 52 px per missing row, reserving space for an empty message or error. |
| Quick entry | 352 × 50 | 15 px radius, 1 px outline, 32 px circular add button. |
| Task row | 52 high | 18 px completion circle, trailing star, minimum 36 × 36 hit targets. No individual row cards. |
| Type | Segoe UI | 18 px semibold header, 15 px titles and input, 14 px actions and count, 13 px time. |

| Role | Color | Use |
| --- | --- | --- |
| Charcoal | `#101719` | Solid shell and dark plus on mint |
| Slate | `#263134` | Input fill and hover |
| Mist | `#F4F7F6` | Task names and heading |
| Silver | `#AAB8B8` | Supporting text, empty circles and inactive stars |
| Seafoam | `#80E5C5` | Checkmark, primary action, focus ring and time |
| Amber | `#FFC66C` | Filled important star |
| Salmon | `#FF9B92` | Error text paired with a clear message |
| Borders | `#708586` and `#344043` | Input outline and decorative dividers, respectively |

Open in 180 ms with a gentle ease-out and close in 130 ms. Keep text at its final size throughout. Show a brief checked state before removing a completed row and moving focus to the next available task. With Windows animations disabled, switch instantly. Stop animation timers at rest. Use system colors in high contrast, a visible 2 px focus outline and distinct filled or outlined shapes for state.

## Desktop behavior

- **Opt in.** Add a visible **Show notch** toggle to the main window. Start with a session-only setting. Keep the existing taskbar entry and exit behavior. Minimizing the workspace leaves the notch usable. Closing Tandone closes both surfaces and ends the session as it does today.
- **Protect the top edge.** Center on the work area of the monitor containing Tandone when enabled. Keep the notch above normal windows, yield to full-screen apps and hide it while a modal reminder needs attention. Respect a top taskbar or auto-hide activation strip by using an inset rounded capsule there. Include **Hide notch** on right-click so a covered browser tab is easy to reach.
- **Handle monitor changes.** Recalculate on DPI, work-area or display changes. Fall back to the primary display if disconnected. On short displays reduce row count before shrinking controls. Exclude transparent corners from hit testing.
- **Keep focus predictable.** Offer **Ctrl+Shift+N** inside Tandone to open quick entry when enabled. Preserve **Ctrl+N** in the workspace. Tab through named controls, Space toggles checks and stars, and Ctrl+Z inside the input edits text. Outside the input it invokes the shared task Undo. Esc returns focus to the prior window, while an outside click leaves focus where the user clicked.

## Implementation order

1. **Prove the shape and window behavior.** Add `src/presentation/notch_window.h` and `.cpp` to the Win32 presentation layer and register the source in `build.ps1` and `CMakeLists.txt`. Start with a static, shaped tool window and native controls. Keep its lifetime in `MainWindow::Impl` but independent of the workspace's minimize visibility. Add notch-specific colors in `theme.h` so the current workspace and dialogs keep their existing palette. Verify placement, focus and minimize/restore before adding motion.
2. **Connect a read-only preview.** Use `repository.counts().active` and fetch the first three rows of an unfiltered `Filter::All` query, dropping completed rows. The existing SQL sorts open rows first. Never derive this preview from the current filtered page. Refresh after changes and on opening. No schema migration or separate database is needed.
3. **Wire up actions once.** Share the existing `TaskService` and its single undo record. Extract ID-based add, complete, star and undo handling from `src/presentation/window.cpp`. Refresh both views, preserve the workspace draft and selection by task ID where possible, and reuse existing reminder and calendar notifications. Guard changes that conflict with a task currently being edited. Route notch keys before workspace shortcuts in `MainWindow::translate`.
4. **Dynamic Notch.** Add a single presenter that chooses the visible activity from read-only snapshots. Wire the deadline query, stopwatch, power schedule and completion events. Test competing states before adding transitions.
5. **Focus Mode.** Add the independent interval timer, task links, daily totals migration and focus controls. Expose its state to the presenter. Verify upgrade from an existing database and a fresh portable installation.
6. **Smart Quick Capture.** Implement the offline parser with bilingual test cases, then add draft review, duplicate lookup and atomic insert. Connect global hotkey registration last so capture is also usable without it.
7. **Polish and verify.** Add the short transitions after the static views work. Exercise the checks below, update `DESIGN.md` and the README when implemented, and document measured results in `docs/VERIFICATION.md`.

## Release checks

- [ ] **Dynamic Notch** — Simulate a deadline during focus with the stopwatch running and a pending restart. Verify priority, one preview per deadline, no exposed title, no interruption to typing and no extra reminder. Use a fake power gateway.
- [ ] **Focus Mode** — Run four intervals with pause, skip, sleep, midnight and system clock changes. Confirm the long break follows four completed sessions, totals survive restart, and time is never counted twice.
- [ ] **Smart Quick Capture** — Test both examples, mixed-direction text, invalid local times, a shortcut conflict, a duplicate outside the current page, literal input, failed writes and one-step Undo of a scheduled starred task while offline.

- [ ] Test zero, one, three, four and thousands of open tasks. Verify count and order while the workspace is filtered, searched or on a later page. Check long Arabic and English titles, emoji and the existing 240 UTF-16 unit limit.
- [ ] Add and complete from the notch, then undo from the workspace and vice versa. Confirm changes survive restart, errors preserve drafts, reminders still fire once and a completed task stops reminding.
- [ ] Test keyboard-only use, Narrator, high contrast, reduced motion, 100–200% scaling, mixed-DPI monitors, taskbar positions, full-screen apps and display disconnects.
- [ ] Run the native tests and portable smoke check. Measure the release build against the documented workload with repeated open, add, complete and collapse cycles. Keep peak working set under **50,000,000 bytes**, including startup. Ship no browser runtime or background service.
