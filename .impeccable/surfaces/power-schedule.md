# Power schedule

Mode: Operate. Extend the existing Windows task manager with a session-only shutdown/restart schedule. User request: allow a user to set any time to shut down or restart. Scope: one action, future local date/time, visible status, cancellation, no forced application closure, existing task behavior preserved.

## Direction contract

THESIS: Make the selected power action and its timing explicit in one compact native utility window. Keep scheduling separate from task dates so finishing a task cannot shut down the computer.

OWN-WORLD: Inherit DESIGN.md: warm ivory canvas, Segoe UI, navy text, coral primary action, geometric sidebar power icon, standard accessible Windows date/time editing, high contrast and DPI support.

STORY: Open Power schedule from the sidebar; choose Shutdown or Restart, a date and a 24-hour time; schedule; see the exact target time; cancel from the same place. Explain the app must stay open and missed times are skipped.

FIRST VIEWPORT: Heading and short purpose, full-width action selector, paired date and time fields, paired schedule/cancel buttons, status, then persistent operating instructions. Everything fits at the minimum 600 by 600 window size.

FORM: Narrow extension of the established native interface, code-led; no concept seed or image comp applies. The signature interaction is the disabled form and available Cancel schedule button while armed.

FINISH: unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance
