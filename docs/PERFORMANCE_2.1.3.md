# Performance and responsiveness · 2.1.3 LTS

## Scope and host

Windows 11 Home build 26300, Core i7-12700H, Intel Iris Xe and NVIDIA
GeForce RTX 3080 Ti Laptop GPU. A virtual display adapter was also present.
The active compositor GPU was not isolated. Windows display, driver, power
and transparency settings were left untouched. Measurements are local to
this host. Windows 10 hardware confirmation remains open.

## Same-host timings

CMake x64 Release. The 2.1.2 baseline used the 6ca8a34 application sources
with a test-only timing block in the native window fixture. The 2.1.3
fixture times the same operations. Values are total milliseconds per batch.
The rounded-control test uses a memory DC, includes the first fill and calls
GdiFlush. The edit test includes validation and history for a 1,000-row
synthetic course.

| Operation | 2.1.2 initial | 2.1.2 repeat | 2.1.3 median of three | 2.1.3 range |
| --- | ---: | ---: | ---: | ---: |
| 120 same-size messages | 196.748 | 786.287 | 3.744 | 0.883–14.418 |
| 120 distinct programmatic sizes | 356.590 | 1,161.433 | 1,121.925 | 1,007.734–1,143.917 |
| 500 identical rounded shapes | 90.641 | 111.507 | 1.706 | 1.498–1.799 |
| 16 single-row edits | 6.161 | 6.723 | 4.737 | 4.209–4.915 |
| Settings positioning, mean ms per step | 0.280 | 0.767 | 0.702 | 0.510–0.758 |

The repeat ran immediately after the final three rounds. The baseline varied
by more than 3× on distinct resizes. A direct compiler build overlapped part
of the timing series, and desktop automation and other processes were active.
The very large changes on duplicate messages and repeated shapes persisted
across runs. The resize and positioning results are too variable to establish
an improvement on every distinct size. The resize batch is outside the live
sizing loop, so it does not benefit from its timer. The edit test exercises
one workbook size. No general scaling factor is inferred.

The requested 60, 120, 240 and 360 Hz pacing tests produced 26, 51, 101
and 151 updates respectively over each 420 ms animation in all three runs.
At 60 Hz the interval medians were 16.664, 16.651 and 16.657 ms. Before the
last scheduler change the first burst after a blocked paint produced seven
updates with an interval around 66 ms. These are tick intervals only.

## Sustained interaction

The opt-in native regression drives the real procedures on off-screen
windows. It uses window-position changes and posted input rather than moving
a physical pointer. The test enters the sizing state, pumps messages, sends
the final exit and checks that no live-resize state remains.

| Phase | Observation |
| --- | --- |
| Move | 2,298 position changes in 30.004 s. Zero layouts, paints or animation ticks. |
| Resize | 2,646 size changes in 30.011 s. 1,282 layout calls totaling 9,862.014 ms, averaging 7.69 ms. The off-screen main surface received no measured paints in this phase. |
| Smooth scrolling | 3,647 wheel events and 3,593 ticks over 60.002 s at a requested 60 Hz. No complete layout pass. The offset changed in 3545 samples and the target settled. The off-screen parent needed no measured paint in this interval. |
| Theme and restore | 30 minimize/restore cycles and 30 theme changes. 582 main WM_PAINT completions during 10.325586 s of active theme intervals, about 56.4 per second. |
| Popups | 100 course-menu open/cancel cycles. Each checked shared ownership, expanded state, intermediate arrow values in both directions and unchanged selection on Escape. |
| Settings | 100 measured reversals after warm-up. Native visibility, transient style release and stale close tokens were checked. See the resource notes below. |
| Blocked paints | Requested 50, 100 and 500 ms. Measured 51.941, 115.909 and 508.087 ms. Each held exactly one main-window tick and reached the final state. The UI thread cannot process input during a synchronous stall. |
| Idle fixture | 60.002 s. 0 measured paints, 0 layouts, 0 ticks and 0 scheduler returns. CPU counter changed from 70,265 to 73,218 ms. Working set changed from 34,455,552 to 32,866,304 bytes. GDI 65 to 65, USER 117 to 76, process handles 358 to 276. |

The idle fixture used 2.953 CPU seconds across the process in 60.002 s.
The monitored pump returned no queued messages and the scheduler remained
asleep. The process counters include work on other threads and teardown.
An earlier run recorded no CPU delta. Attribution of the difference remains
open. These results do not imply zero idle CPU usage.

For the move, resize and scroll phases the input P50/P95/P99 were 0/0/0 ms
at the system clock resolution. The harness posts an input event and pumps
the queue immediately. This is a lower-load case than continuous physical
input arriving while the UI thread is busy.

At the end of the idle phase the cumulative counters showed 6,540 posts,
6,407 acknowledgements, 126 merged updates, 0 skipped deadlines and
0 failed posts. At most 3 distinct destinations held a pending tick
simultaneously. Teardown can remove undelivered ticks and tests can inject
ticks directly. Counts are independent of paint completions.

## Desktop check and limits

The final ZIP ran on this desktop with an isolated, English, dark profile.
The main and Settings windows showed opaque backgrounds. The theme menu
opened and the app exited normally. Its diagnostic file reported 17,097
input messages at 0/0/16 ms P50/P95/P99, 18,509 total at 0/0/16 ms, 196
posts and 196 acknowledgements, 16 merges, 149 paints in 107.269 ms, and
zero post errors. CPU time was 20.984 s in 94.585 s of mixed interaction
with automation active. This session was not an idle CPU test.

A desktop automation click on Pure white dismissed the popup without changing
the selection. In a separate native probe linked to the final runtime, after
the menu opened, mouse move, left down and left up at y=72 of 96 committed
index 1 and changed the live theme to Light. Keyboard selection also passed.
Activation during automation is a possible difference. Physical selection on
the target machine is still a manual check.

Before the final scheduler recovery fix, the package was also tested in English,
light theme and Standard animation in an isolated data directory. Course
selection opened, Escape restored focus, and the settings form scrolled to
its final toggles while the header and bottom buttons stayed fixed. The dark
theme and settings popup were also inspected in isolated local builds.

- That earlier extracted app observed 5,424 input messages with P50/P95/P99 queue
  ages of 0/0/15 ms and 5,818 total messages at 0/0/16 ms. It posted and
  acknowledged 127 animation updates. The monitored procedures completed 79
  paints in 45.219 ms total. These counts cover a mixed session with idle time.
- In a separate dark desktop session the input percentiles were 0/16/16 ms.
  The all-message P99 reached 204 ms. The test did not attribute that outlier
  to a particular operation. Both observed input P95 values were below 50 ms.
- The earlier extracted app consumed 2.094 CPU seconds over a 60-second observation
  with no intentional app input. The working set changed from 21,872,640 to
  21,811,200 bytes and handles from 244 to 245. The desktop remained in use.
  This differs from the controlled idle fixture.
- Queue age uses the low 32 bits of the system tick counter against MSG.time,
  with the last histogram bin covering 1,001 ms and higher. Zero means no
  measurable clock-tick difference. Sent messages and native modal loops can
  bypass the monitored pumps. Completed WM_PAINT messages count individual
  surfaces. They cannot establish compositor FPS, minimum frame rate during
  dragging, mouse-to-photon latency or the performance of other applications.

## Resource sampling

Early measurements compared a cold first close with an immediate final
sample. USER counts varied during repeated creation and teardown of worker
threads and layered windows. A 4-second settling experiment showed 100 to
99 USER objects with 36 GDI objects at both ends. Another showed 96 to 99.
The final regression compares median counts over two ten-cycle samples
100 cycles apart after warm-up. It retains the allowances of two USER and
four GDI objects and checks the exact settings descendant count every time.
This change affects only the test harness. The sustained and three shorter
runs use the same native test binary linked to the release runtime objects.

| Run | GDI median, cycles 40 → 140 | USER median, cycles 40 → 140 | Descendants |
| --- | --- | --- | --- |
| 1 | 38 → 38 | 100 → 101 | 40 |
| 2 | 38 → 38 | 107 → 107 | 40 |
| 3 | 38 → 38 | 108 → 108 | 40 |
| Sustained | 38 → 38 | 107 → 108 | 40 |

These samples do not show sustained per-cycle accumulation. They cannot rule
out smaller leaks over longer runtimes.

## Repeat the checks

Use a native x64 developer prompt with CMake and PowerShell. Run build.bat
with -Tests -Analyze, then scripts/run_tests.ps1 -SkipBuild -Runs 3.
For one sustained run set ATTENDANCEAPP_STRESS=1 and
ATTENDANCEAPP_DIAGNOSTICS=1 in that process and use -Runs 1. The test
runner cleans its isolated data and retains the tail of each log. Capture
phase output while running for the full trace. For the affected machine use
[the Windows 10 checklist](WIN10_VERIFICATION.md).
