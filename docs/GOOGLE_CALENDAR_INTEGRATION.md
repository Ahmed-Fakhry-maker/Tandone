# Google Calendar integration proposal

Status: architecture only; implementation awaits user approval.

## Purpose and scope

Add an optional connection from Tandone to the Google Calendar associated with a user's Google/Gmail account. Use the Calendar API, rather than the Gmail API. Tandone remains the source of truth, and local task creation, editing, reminders, and undo continue to work offline.

Version 1 connects one Google account per task database and publishes to that account's primary calendar. After the user connects and enables task publishing, unfinished tasks with a date/time and an enabled reminder are automatically pushed. Show the number of eligible existing tasks before enabling publishing. Calendar edits do not change Tandone tasks.

This is a proposed exception to PRODUCT.md's current account/network/cloud-sync exclusions. If approved, implementation must update those requirements to describe the optional integration. Retain the native C++14/Win32 application, portable mode, and measured 50,000,000-byte process working-set limit.

## Schedule mapping

The existing task model already provides everything needed:

```text
event start = task.dueAt
event end   = task.dueAt + 15 minutes
notification time = task.dueAt - task.reminderMinutes * 60
```

The proposed 15-minute event length is a display default, not a new task duration. Use transparent/free availability so these reminder events do not block the user's calendar.

For example, a task due at 15:00 with a 15-minute reminder becomes a 15:00-15:15 event with a 14:45 notification. This interpretation preserves both the task time and reminder time; it does not shift the event itself to 14:45.

| Task value | Calendar event value |
| --- | --- |
| `title` | `summary` |
| `dueAt` | `start.dateTime`, formatted as RFC 3339 UTC with `Z` |
| `dueAt + 900` | `end.dateTime`, using the same UTC format |
| `reminderMinutes >= 0` | One `popup` reminder with this lead time |
| Reminder settings | `useDefault: false`, preventing additional default alerts |
| Stable database/task/event identity | Private extended properties identifying Tandone ownership |

Explicit UTC offsets avoid a Windows-to-IANA time-zone mapping dependency for these single events. Windows and Google Calendar display the same instant in their respective local zones. Keep existing daylight-saving validation in `platform/task_time.h`.

Tasks without schedules or with `reminderMinutes == -1` are excluded. Do not use `reminderDeliveredAt` as an export flag: it records only the local native reminder. An already delivered local reminder must not suppress a Calendar update.

When a new export's notification time has already passed, show `Reminder already passed` and skip creating it; rescheduling into the future makes it eligible. If a previously exported task is edited to such a time, remove its managed event and show the same status. Simply reaching the reminder time does not delete an existing event. Google notification delivery depends on the user's Calendar client and notification settings; creating an event cannot guarantee an alert.

## Components and boundaries

```text
MainWindow -> TaskService -> SqliteRepository
                              |
                     atomic task + outbox write
                              |
                  CalendarSyncService (UI thread)
                              |
                  one bounded network worker
                    |                   |
             GoogleOAuthClient    GoogleCalendarClient
                    |                   |
             Windows token store   WinHTTP / Calendar API

worker result -> WM_APP message -> sync service -> SQLite acknowledgement
```

Proposed additions:

| File/component | Responsibility |
| --- | --- |
| `application/calendar_sync_service.h/.cpp` | Eligibility, payload mapping, dispatch, revision checks, retry policy, connection state |
| `application/calendar_gateway.h` | Mockable create/get/patch/delete interface; no Windows UI dependencies |
| `application/calendar_sync_repository.h` | Connection metadata, durable work selection, event mappings, acknowledgements |
| `infrastructure/sqlite_repository.h/.cpp` | Schema migration and atomic task/outbox persistence; implements sync repository interface |
| `infrastructure/google_calendar_client.h/.cpp` | Calendar REST requests and bounded JSON parsing/serialization |
| `infrastructure/google_oauth_client.h/.cpp` | Authorization, token exchange/refresh, account identity, revocation |
| `platform/http_client.h/.cpp` | WinHTTP transport with cancellation, TLS validation, timeouts, response-size limits |
| `platform/google_token_store.h/.cpp` | Windows Credential Manager storage, scoped to the current Windows user |
| `platform/oauth_callback.h/.cpp` | Temporary loopback callback listener for browser sign-in |
| `presentation/window.cpp` | Connect, enable publishing, Sync now, disconnect, and readable sync status |
| `main.cpp` | Dependency composition and coordinated shutdown |

Keep task-domain values independent of OAuth/HTTP. Local writes never wait for Google. All SQLite operations remain on the UI thread; the worker receives one immutable request snapshot and posts one bounded result. It never shares the UI's SQLite handle. Avoid allocating a thread, timer, or in-memory request per task.

## Authorization and portable storage

1. Register a Google Cloud project, enable Calendar API, and configure a Desktop OAuth client and consent screen.
2. On Connect, open the system browser using Authorization Code flow with PKCE S256 and a cryptographically random, single-use `state`.
3. Receive the callback on `127.0.0.1` at an ephemeral port. Bind only to loopback, validate path/state, accept one valid response, and close on success, cancellation, or timeout. This listener exists only during sign-in.
4. Request `https://www.googleapis.com/auth/calendar.events.owned` for the primary calendar, plus `openid email` to identify the connected account. Obtain a stable Google subject and display email from authenticated Google UserInfo before enabling any queued work. Do not request Gmail access or full calendar administration.
5. Obtain a refresh token using Google's desktop offline-access flow. Store it in Windows Credential Manager; keep access tokens in memory. Never write tokens into SQLite, logs, release archives, or the portable folder. Desktop OAuth client configuration is public configuration, not a confidential secret.
6. Bind saved work to the Google subject, database UUID, and connection generation. A different account must never receive the previous account's pending work.

Moving a portable database to another Windows account/computer requires sign-in again. Only resume its existing mappings after the authenticated Google subject matches. A copied database is the same sync identity: version 1 supports one active writer, not simultaneous independent copies across computers. The existing per-data-path mutex does not coordinate different paths or machines.

Disconnect stops dispatch, cancels the active request, removes local credentials, and attempts token revocation. Clearly state that previously published events remain in Google Calendar. Preserve mappings so reconnecting to the same account can reconcile without duplicate exports. A request already accepted by Google may finish despite cancellation; its persisted event identity allows later reconciliation. Account switching pauses the old connection and its work; old-account event cleanup requires reconnecting that account.

## Persistence and atomicity

Add a transactional schema version 2 -> 3 migration without replacing the database or changing existing task IDs/schedules. Older app builds will reject the newer schema as they do today.

Proposed schema additions, with foreign keys and indexes finalized during implementation:

| Table | Main fields and purpose |
| --- | --- |
| `calendar_connections` | Connection ID/generation, stable Google subject, display email, target `primary`, enabled state; no tokens |
| `calendar_metadata` | Stable randomly generated database UUID |
| `calendar_task_state` | Connection + task ID, monotonic desired revision, desired presence/absence, current event generation, last synced revision, status/error |
| `calendar_events` | Connection + task ID + generation, random valid remote event ID, last ETag, remote presence/deletion state |
| `calendar_outbox` | Connection + task ID, desired revision, attempt count, next attempt time, sanitized error; indexed by connection and retry time |

Event/task-state rows must survive task deletion until remote cleanup finishes. Do not cascade-delete them with the task. Do not store another permanent copy of the title in the outbox: load the current task when preparing an upsert. A delete needs only its persisted remote event mapping.

Wrap each task insert/update/remove/restore and its sync-state/outbox mutation in the same SQLite transaction. Cover every existing TaskService undo path. Centralize this persistence rule inside the repository so callers cannot accidentally save a task without recording its pending calendar change. The transaction stores intent, never performs networking.

Use a separate integer revision, not second-resolution `updated_at`, to distinguish rapid edits. Only changes to exported fields or eligibility create work; starring and native reminder acknowledgement do not. Coalesce pending work to the latest desired revision per task/connection, while retaining any earlier event generation still awaiting deletion.

Enabling publishing seeds work in bounded, resumable batches, covering existing tasks regardless of UI search/filter/page. Persist a scan cursor; normal task mutations also enqueue during the scan so tasks cannot fall between batches. Resume after a crash.

## Dispatch, idempotency, and retries

1. After a local transaction commits, wake CalendarSyncService. Also wake on launch, resume, reconnect, a retry deadline, and Sync now.
2. Read at most a small bounded batch of ready work; prepare and dispatch one request at a time. Persist a random UUID-derived, Calendar-compatible event ID before sending the first insert for a new generation.
3. Retry an uncertain insert with the same ID. On duplicate-ID conflict, retrieve that event and validate its private Tandone ownership markers before treating it as this app's event. Never adopt an unrelated event.
4. Update only Tandone-managed fields using patch. Use ETags/conditional writes; on precondition failure, retrieve the current event, verify ownership, and reconcile. Tandone's exported fields win on the next local change or explicit reconciliation; unrelated user fields remain intact. Do not add attendees or invitations.
5. Apply results against their exact connection, task revision, and event generation. Record a successful remote side effect even when a newer local revision exists, but do not acknowledge or clear that newer revision. Reconcile the latest desired state next.
6. Treat delete of an already missing/cancelled owned event as success. Once deletion is confirmed, preserve its tombstone; a later reopen/undo that needs an event allocates a fresh generation/ID. Never reuse a deleted event's ID. If a delete is still in flight when Undo occurs, finish reconciling that generation before creating the replacement.
7. An unexpected remote deletion is not a local task deletion. Show a recoverable status; Sync now may explicitly republish a still-eligible task with a fresh generation. No continuous polling or webhook service in version 1.

Retry offline/network failures, 429, rate-limit-specific 403, and transient 5xx using exponential backoff with jitter and a cap; honor Retry-After when supplied. Refresh once on 401, then pause with `Reconnect required` if authorization fails. Invalid payloads and permanent permission errors stop retrying that item and display an actionable status. Other tasks and local reminders remain usable. Persist retry deadlines across restarts and redact credentials from diagnostics.

## Task lifecycle and user experience

| Action | Proposed behavior |
| --- | --- |
| Add an eligible task | Commit locally, show Pending, create event asynchronously |
| Rename or change schedule/reminder | Patch the managed event to the latest task values |
| Complete/delete/remove schedule/disable reminder | Queue deletion of the managed event, including after a previous uncertain insert |
| Reopen or Undo | Reconcile final local state; restore/update an existing event or create a fresh generation after deletion |
| Star/unstar or dismiss native reminder | No calendar work |
| Work offline or close with pending changes | Persist work and resume next launch/reconnect |
| Change an event directly in Google Calendar | Do not import changes; explain that Tandone manages its published fields |

Provide a native Google Calendar settings dialog with Connect, the connected email, Enable publishing, Sync now, and Disconnect. Display per-task Pending, Synced, Reminder already passed, or Needs attention, plus a compact connection summary. This document defines behavior, not a visual redesign.

Keep local native reminders enabled by default and explain that both Tandone and Calendar can alert. Google delivers already-published reminders independently of Tandone's process. Task changes made offline or just before closing cannot affect Google until successfully synchronized; show pending work on exit without preventing local task use.

## Implementation sequence and acceptance checks

1. Introduce the sync interfaces, pure schedule mapping, schema migration, and transactional outbox. Test migration from versions 1 and 2, rollback on failure, Unicode, disabled reminders, same-second edits, all undo paths, and bounded seeding.
2. Add WinHTTP transport, bounded JSON handling, OAuth/PKCE/callback, and the Windows token store. Test callback mismatch/timeout/cancel, revoked/expired authorization, account mismatch, and portable reauthentication. Select and pin a small C++14-compatible JSON dependency with license review; do not concatenate JSON manually.
3. Add the single worker and reconciliation engine. Use a fake gateway to test response loss after successful insertion, duplicate conflicts, edit/delete/undo during requests, restart at each persistence boundary, tombstones, conditional-update conflicts, rate limits, and permanent errors.
4. Add native settings/status UI and update PRODUCT.md, README.md, architecture, build/link settings, and packaging. Link Windows networking/security libraries as needed; ship no helper runtime or credentials.
5. After implementation approval and OAuth setup, verify a real test calendar: create, edit, notification offset, complete/delete, Undo/reopen, disconnect/reconnect, offline recovery, restart, and moving the portable folder. Delete only events created by this test.
6. Run the existing core tests and portable verification. Repeat the documented 10,000-task lifetime-peak memory workload with disconnected, connected, active sync, and failure/backoff states; the same 50 MB criterion applies. Check that typing, paging, and local reminders remain responsive during network timeouts.

No implementation, database migration, OAuth registration, account connection, or remote event creation is performed as part of this proposal. Real end-to-end validation will require Google Desktop OAuth client configuration and interactive account consent.

## References

- Existing code: `src/domain/task.h`, `src/application/task_service.h`, `src/application/task_repository.h`, `src/infrastructure/sqlite_repository.cpp`, `src/platform/task_time.h`, `src/platform/reminder.h`, `src/presentation/window.cpp`, and `src/main.cpp`.
- [Current desktop architecture](ARCHITECTURE.md).
- [Google desktop OAuth, PKCE, loopback callbacks, and revocation](https://developers.google.com/identity/protocols/oauth2/native-app).
- [Google Calendar authorization scopes](https://developers.google.com/workspace/calendar/api/auth).
- [Event fields, IDs, timestamps, and reminder overrides](https://developers.google.com/workspace/calendar/api/v3/reference/events/insert).
- [Calendar API error handling](https://developers.google.com/workspace/calendar/api/guides/errors).
- [ETags and conditional resource updates](https://developers.google.com/workspace/calendar/api/guides/version-resources).

Google documentation reviewed on 2026-12-05. Proposed product defaults are decisions in this document, not requirements imposed by Google.
