#include "animation/metrics.h"
#include "animation/scheduler.h"
#include <psapi.h>
namespace attendance {
PerformanceCounters &Counters() {
  static PerformanceCounters counters;
  return counters;
}
bool DiagnosticsEnabled() {
  static const bool enabled = [] {
    wchar_t flag[2]{};
    return GetEnvironmentVariableW(L"ATTENDANCEAPP_DIAGNOSTICS", flag, 2) ==
               1 &&
           flag[0] == L'1';
  }();
  return enabled;
}
void ObserveMessage(const MSG &msg) {
  if (!DiagnosticsEnabled())
    return;
  auto &c = Counters();
  // MSG::time stores only the low DWORD. Subtraction is modulo 2^32.
  auto delay =
      std::min<DWORD>(static_cast<DWORD>(GetTickCount64()) - msg.time, 1001);
  ++c.delay[delay];
  if ((msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST) ||
      (msg.message >= WM_MOUSEFIRST && msg.message <= WM_MOUSELAST))
    ++c.input[delay];
}
WorkSample::WorkSample(bool measureLayout)
    : start(DiagnosticsEnabled() ? PerformanceNowUs() : 0),
      layout(measureLayout) {}
WorkSample::~WorkSample() {
  if (!start)
    return;
  auto &c = Counters();
  auto now = PerformanceNowUs();
  if (layout) {
    ++c.layouts;
    c.layoutUs += now - start;
  } else {
    if (!c.first)
      c.first = start;
    c.last = now;
    ++c.paints;
    c.paintUs += now - start;
  }
}
std::string PerformanceReport(int requested) {
  if (!DiagnosticsEnabled())
    return {};
  auto &c = Counters();
  std::ostringstream out;
  auto summarize = [&](const char *name, const auto &hist) {
    uint64_t total = 0;
    for (auto count : hist)
      total += count;
    out << name << "_samples=" << total;
    for (int q : {50, 95, 99}) {
      uint64_t running = 0;
      for (size_t i = 0; i < hist.size(); ++i) {
        running += hist[i];
        if (running * 100 >= total * q) {
          out << " p" << q << "_ms=" << (total ? std::to_string(i) : "n/a");
          break;
        }
      }
    }
    out << "\n";
  };
  summarize("queue", c.delay);
  summarize("input", c.input);
  out << "layout_count=" << c.layouts << " layout_us=" << c.layoutUs
      << " main_paints=" << c.mainPaints << " paint_count=" << c.paints
      << " paint_us=" << c.paintUs << " paint_span_us=" << c.last - c.first
      << "\nscroll_requested_hz=" << requested
      << " adaptive_ceiling_hz=" << c.cap.load()
      << " posted=" << c.posted.load() << " acknowledged=" << c.ticks
      << " pending_windows_peak=" << c.peak.load()
      << " merged=" << c.merged.load()
      << " skipped_deadlines=" << c.missed.load()
      << " idle_wait_returns=" << c.wakes.load()
      << " post_errors=" << c.failed.load() << "\n";
  HANDLE process = GetCurrentProcess();
  DWORD handles = 0;
  PROCESS_MEMORY_COUNTERS memory{sizeof(memory)};
  GetProcessHandleCount(process, &handles);
  GetProcessMemoryInfo(process, &memory, sizeof(memory));
  FILETIME created{}, exited{}, kernel{}, user{}, now{};
  GetSystemTimeAsFileTime(&now);
  GetProcessTimes(process, &created, &exited, &kernel, &user);
  auto ticks = [](FILETIME f) {
    return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime;
  };
  out << "process_cpu_ms=" << (ticks(kernel) + ticks(user)) / 10000
      << " elapsed_ms=" << (ticks(now) - ticks(created)) / 10000
      << " working_set=" << memory.WorkingSetSize
      << " peak_working_set=" << memory.PeakWorkingSetSize
      << " gdi=" << GetGuiResources(process, GR_GDIOBJECTS)
      << " user=" << GetGuiResources(process, GR_USEROBJECTS)
      << " handles=" << handles << "\n";
  return out.str();
}
} // namespace attendance
