# Architecture: AttendanceApp 2.1 LTS

The application is a C++17 / Win32 executable backed by independently compiled object modules in AttendanceRuntime. main.cpp delegates to the application entry point. Implementations do not include other .cpp files.

| Module | Responsibility |
| --- | --- |
| app | Window routing, documents, recovery and user workflows |
| core | Platform declarations, text/encoding/CSV and six-state vocabulary |
| model | Canonical workbook, filtering, statistics, transactional operations and undo |
| storage | Atomic bounded I/O, V1-V6 codec and backup retention policy |
| settings | Preferences, shortcuts, background font cache |
| ui | Native controls, searchable modal picker, roll call, layout and themes |
| animation | Scheduling, particles and shared animation state |
| localization | Editable catalog and independent Hong Kong vocabulary |
| reports | Immutable snapshots, bounded worker, CSV/HTML/PPTX/database exports |
| tests | In-application parser checks; standalone tests are in the root tests directory |

## Data and operations

The UI thread owns workbook/window/preferences state. The active course owns its record vector; no second mutable record collection is synchronized. Each record retains date/lesson label, student name, status key and note. Core status helpers centralize the six categories, required-note rule, eligible denominator and rate display. Unknown legacy status strings are preserved and count as Other.

The exact lesson filter is separate from advanced text search. Model operations validate a candidate workbook before committing, add one history snapshot and mark the document dirty. Lesson and course operations therefore share validation and undo with the UI. Whole-workbook history remains bounded by count and bytes. Names identify students only within a course.

Normal serialization is V6. Its structure matches V5, while its header identifies the new status semantics. V5 downgrade uses a copied workbook and does not mutate live state. Old-format overwrite protection happens during saving, not opening. Existing physical data limits are retained.

## Workers and reports

Font enumeration publishes a synchronized cache. Animation workers coalesce posted messages and never draw native controls directly. The lazy report worker accepts at most two outstanding snapshots and returns completion on the UI thread. CSV/HTML/database/PPTX generation and report file writes run on that worker; snapshot capture remains on the UI thread. Shutdown finishes accepted writes before joining workers.

Report labels are captured with the data. CSV/HTML/PPTX use the statistics period; the database mirror intentionally includes the full workbook. PowerPoint chart arithmetic uses 64-bit products and is tested with synthetic counts without large files.

## Painting and settings

ui/redraw owns UI-thread redraw transactions and buffered control frames. RedrawScope preserves a hidden window's visibility and counts nested scopes per HWND, so an inner layout cannot resume an outer update. Changed text is scheduled once; unchanged text is ignored. It deliberately never sends WM_SETREDRAW(TRUE) to an initially hidden window, as documented by [Microsoft's WM_SETREDRAW contract](https://learn.microsoft.com/en-us/windows/win32/gdi/wm-setredraw).

Settings uses buffered child painting and a clipped viewport, without steady-state WS_EX_COMPOSITED or WS_EX_LAYERED. The main window uses per-control buffers because whole-window WS_EX_COMPOSITED caused missing native controls on the validation host. First showing either window explicitly repaints its complete child tree after hidden initialization. The application and test executable share the Common Controls v6 manifest, which enables native list-view double buffering. Owner-drawn buttons, toggles, statistics, headers and closed combos complete background/text/effect painting in a temporary buffer before presenting it. Native edit hover animation draws the border without invalidating the text client. Routine table changes preserve content instead of restarting a whole-list reveal. Theme ticks queue painting. Appearance attributes are applied on initialization and at theme boundaries. Win10 uses a native caption when the corner capability probe fails. Native light/dark theme calls are cached per HWND.

Settings is a single row-major responsive form with labels above values, deferred layout positioning, one heading, shared actions, keyboard order and focus scrolling. Hidden prewarming finishes creation/theme/layout before the explicit ShowSettingsWindow call. There is no basic/advanced expansion state. Appearance preferences retain their existing persistence keys.

## Build and localization

VERSION is the numeric version source. CMake and the direct MSVC generator derive version.h, resource metadata and the application manifest in build/generated. Existing resource entry files are retained as compatibility entry points; the .in templates are authoritative. All targets use the static MSVC runtime. Normal builds exclude tests; opted-in tests reuse AttendanceRuntime objects and the same build directory. Visual Studio receives an object-target-only MSBuild import that disables the otherwise redundant Lib task; dependents link the explicit object files.

catalog.json is the editable translation source. Node regenerates catalog_data.h; --check performs no rewrite. Hong Kong vocabulary is also maintained in the independent zh_hk_strings.h dictionary. New feature phrases and the unified-settings appearance options are supplied for all 20 languages; missing legacy phrases use English outside Simplified Chinese; linguistic/visual review coverage is recorded separately from mechanical key coverage.

See [Testing and storage](TESTING_AND_STORAGE.md) for generated-file ownership, budgets and cleanup, and [the 2.1.3 audit](V2.1.3_AUDIT.md) for actual validation.


## 2.1.1 LTS maintenance

Settings owns a fixed title, persistence warning and footer plus a clipped viewport. The viewport contains one movable content window; option controls belong to that nested content window. Scrolling moves that container, not every individual field. Test lookup follows the Attendance.SettingsContent property. Layout uses actual translated text metrics. Cached hide/show and temporary-popup destruction have separate lifecycles.

Shared motion helpers define cubic Bezier curves, rounded surfaces, paper clipping, 20 ms item staggering and stable-width numeric drawing. Native ComboBox data/selection messages are retained, while the shared Tools popup renders and handles settings/course choices. The native list is hidden. The shared popup owns reveal, closing, scrolling, selected-item visibility and continuous arrow motion. Popup dimensions are bounded after anchor sizing against the anchor monitor work area.

Operation feedback has per-operation IDs and working/success/warning/failure/cancelled states. Working indicators appear after 150 ms; a success result alone enables the completion check. Windows and painting are handled on the UI thread.

Document save/import and backup writes use the bounded worker queue. The UI owns document mutation and revision checks; workers own immutable payloads. The pure workbook decoder returns its active-course index instead of modifying Document. Background report rendering uses a scoped thread-local translation language and captured date/range/template values rather than the live settings. Each queued completion retains its original window and a window-generation token; retired windows do not receive callbacks.

## 2.1.2 LTS maintenance

Growing UI mutations validate a copied whole workbook before adding undo history or committing live data. Course creation/rename reject duplicate names consistently with templates. Existing V1-V6 parsing and V5 downgrade semantics remain intact. Embedded NUL is rejected at text boundaries.

Roster CSV parsing is transactional and bounded. Only the first nonblank record can be a header; malformed quotes/UTF-8 reject the complete input. Spreadsheet-facing CSV quotes and prefixes formula-like text; database and workbook serialization stay lossless. PPTX XML replaces XML 1.0 forbidden control characters.

Edit controls track IME composition. Main and modal loops dispatch composing key events before shortcuts/default dialog handling. Enter activates focused Cancel correctly; unmodified letter/number shortcuts do not interrupt text entry. Combo type-ahead supports spaces and repeated-letter cycling.

## 2.1.3 maintenance

See [module boundaries and lifetime rules](REFACTORING_2.1.3.md) and
[performance measurements](PERFORMANCE_2.1.3.md). The UI thread owns windows,
layout caches, active preferences, documents and GDI resources. The scheduler
advances channel values on a worker and posts asynchronous notifications.
Report jobs own immutable input snapshots. Their callbacks run only on the UI
thread while the original owner generation is valid.
