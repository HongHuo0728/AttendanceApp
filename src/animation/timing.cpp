#include "animation/scheduler.h"
namespace attendance {
uint64_t AnimationNowMs() {
  using namespace std::chrono;
  return (uint64_t)duration_cast<milliseconds>(
             steady_clock::now().time_since_epoch())
      .count();
}

uint64_t PerformanceNowUs() {
  static LARGE_INTEGER frequency = [] {
    LARGE_INTEGER value{};
    QueryPerformanceFrequency(&value);
    return value;
  }();
  LARGE_INTEGER counter{};
  QueryPerformanceCounter(&counter);
  if (frequency.QuadPart <= 0)
    return 0;
  const uint64_t wholeSeconds =
      static_cast<uint64_t>(counter.QuadPart / frequency.QuadPart);
  const uint64_t remainder =
      static_cast<uint64_t>(counter.QuadPart % frequency.QuadPart);
  return wholeSeconds * 1000000ull +
         remainder * 1000000ull / static_cast<uint64_t>(frequency.QuadPart);
}

void RecordMaximum(std::atomic_uint64_t &maximum, uint64_t value) {
  uint64_t current = maximum.load(std::memory_order_relaxed);
  while (current < value && !maximum.compare_exchange_weak(
                                current, value, std::memory_order_relaxed)) {
  }
}

double EaseInOut(double value) {
  value = std::clamp(value, 0.0, 1.0);
  return value < 0.5 ? 4.0 * value * value * value
                     : 1.0 - std::pow(-2.0 * value + 2.0, 3.0) / 2.0;
}

double EaseOut(double value) {
  value = std::clamp(value, 0.0, 1.0);
  return 1.0 - std::pow(1.0 - value, 3.0);
}

double CubicBezierEase(double value, double x1, double y1, double x2,
                       double y2) {
  value = std::clamp(value, 0.0, 1.0);
  if (value <= 0 || value >= 1)
    return value;
  auto sample = [](double t, double p1, double p2) {
    double inverse = 1.0 - t;
    return 3.0 * inverse * inverse * t * p1 + 3.0 * inverse * t * t * p2 +
           t * t * t;
  };
  double low = 0.0;
  double high = 1.0;
  double t = value;
  for (int i = 0; i < 12; ++i) {
    t = (low + high) * 0.5;
    if (sample(t, x1, x2) < value)
      low = t;
    else
      high = t;
  }
  return sample(t, y1, y2);
}

double ElasticOut(double value) {
  value = std::clamp(value, 0.0, 1.0);
  if (value <= 0.0 || value >= 1.0)
    return value;
  constexpr double c4 = (2.0 * 3.14159265358979323846) / 3.0;
  return std::pow(2.0, -10.0 * value) * std::sin((value * 10.0 - 0.75) * c4) +
         1.0;
}

COLORREF BlendColor(COLORREF from, COLORREF to, double amount) {
  amount = std::clamp(amount, 0.0, 1.0);
  auto mix = [&](int a, int b) {
    return (int)std::lround(a + (b - a) * amount);
  };
  return RGB(mix(GetRValue(from), GetRValue(to)),
             mix(GetGValue(from), GetGValue(to)),
             mix(GetBValue(from), GetBValue(to)));
}


} // namespace attendance
