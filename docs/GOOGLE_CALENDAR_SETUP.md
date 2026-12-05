# Connect Tandone to Google Calendar

Local tasks require no account. Calendar publishing is optional and uses a separate **Tandone** calendar in your Google account.

## One-time setup

1. In [Google Cloud Console](https://console.cloud.google.com/), create/select your application project and enable **Google Calendar API**.
2. Configure the OAuth consent screen/audience. For personal testing, add your Google account as a test user when required by the project's audience settings.
3. Create an OAuth client of type **Desktop app**, then download its JSON file. A Web app or service-account file will not work.
4. In Tandone, open **Google Calendar** in the sidebar, choose **Load client file**, and select that file. Retain the same OAuth client for this database; a different OAuth app cannot manage the original app's calendars.
5. Choose **Connect Google**. In your browser, sign in and allow the permissions. Return to Tandone when finished; the callback tab may be closed.
6. Review the connected email and number of tasks with future reminders, then select **Automatically publish tasks with future reminders**.

Tandone requests permission to manage calendars it creates, read calendar names/details for setup recovery, and identify your account. It does not request Gmail access or access to other calendars' event contents. Google controls consent verification and testing restrictions. Testing-mode grants may require periodic reconnection; configure the appropriate publishing mode for wider distribution.

See Google's [desktop OAuth guide](https://developers.google.com/identity/protocols/oauth2/native-app) and [scope reference](https://developers.google.com/workspace/calendar/api/auth).

## Reminder behavior

A 15:00 task with a 15-minute reminder becomes a 15:00-15:15 private/free event and a 14:45 popup reminder. Allow notifications in your Calendar client and device; API insertion does not guarantee an alert appears.

Tasks without a schedule or enabled reminder stay local. A new export with a past reminder is skipped; reschedule it into the future. Native Tandone reminders stay enabled too, so both apps can alert.

Edits update events. Completing/deleting a task, disabling its reminder, or clearing its schedule removes the event. Undo/reopen reconciles the final task state. Calendar edits do not change Tandone; a later task change can overwrite fields Tandone manages. Avoid adding guests to these reminder events.

## Recovery and portable use

- **Pending:** saved locally, waiting for network work/retry.
- **Synced:** Google accepted this task revision.
- **Reminder already passed:** reschedule into the future.
- **Needs attention / error:** fix the connection/problem and choose **Sync now**.
- **Reconnect required:** choose **Connect Google** again.
- A deleted/missing remote event is republished only after **Sync now**, with a fresh ID.

Keep Tandone open and online to send changes before the reminder time. Already published Calendar reminders can alert after it closes. Offline edits cannot affect Google until synchronization succeeds.

Uncheck automatic publishing to pause it. **Disconnect** removes this Windows account's token and attempts revocation. Both actions leave published events in Calendar. For cleanup, remove the dedicated Tandone calendar in Google Calendar after disconnecting. If offline revocation could not be confirmed, remove Tandone from your Google account's third-party connections.

A different Windows account/computer requires sign-in to the same Google account. Task data and pending work travel with the database; tokens do not. Close Tandone before moving/copying its folder, and use one active database copy.

## Verify alerts

Create a clearly named test task with a reminder sufficiently far in the future. Check its title, time and reminder in Calendar, then verify editing, completion, Undo, offline recovery and an actual device notification. Live Google validation has not been completed without a Desktop OAuth client and interactive account consent in this development session.
