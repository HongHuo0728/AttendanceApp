# AttendanceApp 2.1.3 LTS · Refactoring record

## Window and model ownership

The application still has one UI thread and one active workbook. The changes
preserve this constraint. The table lists the units to edit for each behavior.

| Area | Ownership and boundary |
| --- | --- |
| Startup | app/application.cpp initializes the process, runs RunMessageLoop, then shuts down workers and GDI resources. The loop retains IME and dialog routing. |
| Main window | app/main_window.cpp delegates creation and commands to CreateMainControls and HandleMainCommand. The procedure retains system and notification routing. |
| Layout | ui/layout.cpp owns the single main window cache. The handle is checked on reuse and WM_DESTROY cancels the private timer and discards measurements. |
| Settings | settings_controls creates the viewport and reparents fields. settings_fields translates, populates and applies values. settings_layout measures and moves content. settings_window owns messages, visibility and close serials. |
| Appearance | title_bar centralizes optional DWM attributes and transient opacity. theme owns palette interpolation, fonts and brushes. No blur or composition fallback is installed. |
| Drawing | ui/gdi.h owns selected objects, window DCs, compatible bitmaps and memory DCs. motion owns rounded tiles. redraw retains the nested visibility-aware redraw transaction. |
| Animation | animation/timing contains monotonic clocks, easing and color interpolation. scheduler owns waits and animation state transitions. metrics contains opt-in aggregate instrumentation. |
| Menus and combo boxes | popup_navigation owns row lookup, type-ahead, scrolling and selection. popup_paint owns buffer and paint logic. popup_menu hosts the modal loop, placement and capture. Combo boxes still hold native items and selection. The retired separate list animation and snapshot popup were removed. |
| Roll call and statistics | roll_call_layout measures the form. roll_call_session edits the working copy. roll_call owns window lifetime. chart_render computes chart geometry and paints. statistics owns scrolling and the chart window. |
| Transactions | Model operations and app validation use CommitWorkbook for complete candidates. ChangeRecords prepares sorted unique row replacements, validates the full projected workbook and takes one pre-edit snapshot before non-throwing moves. Failed validation publishes nothing. Undo and redo move snapshots instead of copying strings. |
| Storage | storage/envelope handles the outer ATTD1, XOR and Base64 operations. workbook_codec retains versioned parsing, size validation and serialization. storage/files retains atomic replacement. |
| Reports and language | ppt_shapes and ppt_package provide drawing and OOXML parts. powerpoint prepares slides and snapshots. HTML and CSV share the same six localized status labels and preserve unknown legacy values. Report generation keeps its existing UI-language snapshot. |
| Background work | reports/jobs centralizes capacity and owner generation registration. Outstanding work includes completed callbacks awaiting dispatch. A stopped queue drains accepted writes and discards callbacks. A destroyed or reused owner cannot consume an older result. |

## Caches and scheduling

- A pure window move leaves layout unchanged. The live sizing timer coalesces
  changes at a nominal 15 ms interval. Exit cancels pending work and checks
  the final client size. Scrollbar changes can cause up to three measurement
  passes before child placement. Text metrics depend on the font, string and
  available wrapping width. Density affects geometry on every full layout.
  Scrolling reuses placements with a different offset.
- The settings cache keys on window, size, font, language, text scale, density,
  save-feedback state and a readiness property on the current HWND. Smooth
  scroll moves the clipped content container. The fixed footer stays outside.
- Rounded shapes use a 12-slot thread-local ring keyed by dimensions, radius,
  fill, outline and background. Each tile is limited to 65,536 pixels. The
  scratch bitmap is limited to 1,048,576 pixels. Text is painted at native
  resolution. GDI selection is restored before deletion. Failed allocations
  fall back to direct drawing. The single chart buffer resets on destruction.
  Roll call only needs a clipped solid fill behind native child controls.
- The worker advances channels by elapsed time, skips missed deadlines and
  coalesces one pending tick per destination. Registration and posting are
  serialized with removal. Only asynchronous posts occur inside the lock.
  Three consecutive blocked updates halve the live ceiling down to 15 Hz.
  Twelve healthy updates restore 15 Hz at a time up to 360 Hz. Ordinary
  animation still targets 60 Hz. A new worker or a new burst after 250 ms
  of inactivity starts without pressure inherited from an earlier burst. Scroll preferences are never rewritten.
- Performance histograms live on the UI thread. Worker counters are atomic.
  Diagnostics are read once per process. Report creation occurs after shutdown
  of the animation thread. There is no network output.

## Remaining constraints

The UI state and main/settings caches still assume a single instance of each
window type. The edit path still validates the workbook and serializes undo
history in proportion to total data size. Full replacements, exports and
quick roll call still require snapshots. No new persistence format, student
identifier, encryption mechanism or audit trail was introduced.
