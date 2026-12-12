# AttendanceApp v2.1.3 LTS

## Settings

- Fixed an extra button outline under Close on the first opening. Retry and the save warning now appear only when saving preferences fails.
- Reworked closing and reopening so a reversed animation can finish without an earlier close hiding the new session. A hidden settings window releases its temporary layered style.
- Kept the fixed footer, smooth scroll preference, animation levels, particle controls and 60–360 Hz scroll target.

## Interface and Motion

- Removed the acrylic fallback and extended glass frame. Windows 10 and 11 use opaque client areas. The dark theme keeps its black canvas and charcoal controls. Light mode remains available.
- Kept ordinary Windows title bars on systems without the newer caption controls.
- Reused antialiased rounded surfaces, clipped chart painting to the damaged region and removed a full-window bitmap copy from quick roll call.

## Operation Feedback and Responsiveness

- Moving an unchanged window no longer triggers layout. Live resizing combines repeated changes and checks the final bounds after release.
- The scheduler skips obsolete deadlines and limits pending ticks to one per destination. Under sustained backpressure it reduces the live update rate and recovers without changing saved preferences.
- Optional local diagnostics summarize queue age, paint and layout costs, animation pressure and resource usage. They are disabled by default.

## Bug Fixes

- Protected mouse capture when dismissing a menu after focus changed. Reused the shared popup for settings and course choices.
- Handled failed deferred positioning and avoided repeated tracking requests on every pointer movement.
- Kept partial bytes from escaping a failed Base64 decode. Validated sparse attendance changes against the full workbook before changing live records or history.
- Consolidated report ownership checks, menu navigation, settings layout, roll-call state and PowerPoint package generation.

## Verification

- Built and checked both CMake and direct MSVC x64 Release executables on Windows 11. Native analysis, module, localization and version checks completed.
- Three isolated regression runs passed, including compatibility, recovery, export and 20-language layout checks. Simulated 50, 100 and 500 ms paint stalls left one pending main-window update each.
- Checked all five ZIP entries and opened the extracted application with isolated settings. See the verification record for desktop automation limits and pending Windows 10 checks.

## Compatibility and Notes

- Local x64 build for the 2.1 LTS line. V1–V6 reading, V6 saving and separate V5 export are preserved. No new student identifier or file format is required.
- The original Windows 10 report included desktop-wide pointer lag and very low frame rates. The suspect rendering path has been removed. Reproduction and performance confirmation on that computer remain pending.
- See [Windows 10 retest instructions](WIN10_VERIFICATION.md), [performance measurements](PERFORMANCE_2.1.3.md) and [the verification record](V2.1.3_AUDIT.md).
