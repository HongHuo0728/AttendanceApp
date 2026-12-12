#pragma once
#include "core/platform.h"
namespace attendance {
// Histograms belong exclusively to the UI thread. Only the producer counters
// cross threads.
struct PerformanceCounters {
  std::atomic_uint64_t posted{}, merged{}, missed{}, peak{}, wakes{}, failed{};
  std::atomic_int cap{360};
  std::array<uint64_t, 1002> delay{}, input{};
  uint64_t mainPaints{}, paints{}, paintUs{}, layouts{}, layoutUs{}, ticks{},
      first{}, last{};
};
PerformanceCounters &Counters();
bool DiagnosticsEnabled();
void ObserveMessage(const MSG &msg);
std::string PerformanceReport(int requested);
class WorkSample {
  uint64_t start;
  bool layout;

public:
  explicit WorkSample(bool measureLayout = false);
  ~WorkSample();
};
} // namespace attendance
