#include "animation/scheduler.h"
#include "animation/metrics.h"
#include "animation/state.h"
#include "core/constants.h"
#include "settings/state.h"

namespace attendance {

double EaseInOut(double value);
void EnsureAnimationThread();
uint32_t EffectiveAnimationDuration(AnimChannel channel, uint32_t durationMs);

void SignalAnimationScheduler() {
  if (!Animations().animationWakeEvent) {
    std::lock_guard<std::mutex> guard(Animations().animationWakeMutex);
    Animations().animationWakeGeneration.fetch_add(1);
  }
  if (Animations().animationWakeEvent)
    SetEvent(Animations().animationWakeEvent);
  Animations().animationWakeCondition.notify_all();
}

void EnsureAnimationThread() {
  if (Animations().animationThread.joinable())
    return;
  // Backpressure belongs to the current burst, never to a future worker.
  Counters().cap = 360;
  Animations().animationShutdown = false;
  Animations().animationWakeEvent =
      CreateEventW(nullptr, FALSE, FALSE, nullptr);
  Animations().animationThread = std::thread([] {
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr,
                                          CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                          TIMER_ALL_ACCESS);
    if (!timer)
      timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);

    using Clock = std::chrono::steady_clock;
    Clock::time_point nextDeadline{};
    Clock::time_point nextStandardDeadline{};
    Clock::time_point idleSince{};
    int scheduledFps = 0;
    int overloaded = 0, healthy = 0;
    auto &metrics = Counters();
    std::vector<std::pair<HWND, UINT_PTR>> doneWindows;
    doneWindows.reserve(8);
    uint64_t generation = 0;
    auto waitForFallbackWake = [&](Clock::time_point deadline) {
      std::unique_lock<std::mutex> lock(Animations().animationWakeMutex);
      if (deadline == Clock::time_point::max()) {
        Animations().animationWakeCondition.wait(lock, [&] {
          return Animations().animationShutdown.load() ||
                 Animations().animationWakeGeneration.load() != generation;
        });
      } else {
        Animations().animationWakeCondition.wait_until(lock, deadline, [&] {
          return Animations().animationShutdown.load() ||
                 Animations().animationWakeGeneration.load() != generation;
        });
      }
      return Animations().animationShutdown.load() ||
             Animations().animationWakeGeneration.load() != generation;
    };

    while (!Animations().animationShutdown.load()) {
      generation = Animations().animationWakeGeneration.load();
      bool hasActiveAnimation = false;
      bool hasSmoothScroll = false;
      {
        std::lock_guard<std::mutex> lock(Animations().animMutex);
        for (const auto &hwndEntry : Animations().animations) {
          for (const auto &channelEntry : hwndEntry.second) {
            if (!channelEntry.second.active)
              continue;
            hasActiveAnimation = true;
            if (channelEntry.first == (int)AnimChannel::SmoothScroll) {
              hasSmoothScroll = true;
            }
          }
        }
      }

      if (!hasActiveAnimation) {
        if (idleSince == Clock::time_point{})
          idleSince = Clock::now();
        scheduledFps = 0;
        nextDeadline = {};
        nextStandardDeadline = {};
        if (Animations().animationWakeEvent) {
          WaitForSingleObject(Animations().animationWakeEvent, INFINITE);
        } else {
          waitForFallbackWake(Clock::time_point::max());
        }
        if (DiagnosticsEnabled())
          ++metrics.wakes;
        continue;
      }

      if (idleSince != Clock::time_point{}) {
        if (Clock::now() - idleSince >= std::chrono::milliseconds(250)) {
          metrics.cap = 360;
          healthy = overloaded = 0;
        }
        idleSince = {};
      }
      int targetFps =
          hasSmoothScroll
              ? std::clamp(Settings().scrollAnimationFps.load(), 60, 360)
              : 60;
      targetFps = std::min(targetFps, metrics.cap.load());
      auto frameDuration = std::chrono::duration_cast<Clock::duration>(
          std::chrono::duration<double>(1.0 / targetFps));
      auto nowClock = Clock::now();
      if (scheduledFps != targetFps ||
          nextDeadline.time_since_epoch().count() == 0) {
        nextDeadline = nowClock + frameDuration;
        scheduledFps = targetFps;
      }

      bool wakeRequested = false;
      if (timer) {
        auto waitDuration = nextDeadline - Clock::now();
        LONGLONG ticks100ns = std::max<LONGLONG>(
            1,
            std::chrono::duration_cast<std::chrono::nanoseconds>(waitDuration)
                    .count() /
                100);
        LARGE_INTEGER due{};
        due.QuadPart = -ticks100ns;
        if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
          if (Animations().animationWakeEvent) {
            HANDLE handles[] = {Animations().animationWakeEvent, timer};
            wakeRequested = WaitForMultipleObjects(2, handles, FALSE,
                                                   INFINITE) == WAIT_OBJECT_0;
          } else {
            wakeRequested = waitForFallbackWake(nextDeadline);
          }
        } else {
          wakeRequested = waitForFallbackWake(nextDeadline);
        }
      } else {
        wakeRequested = waitForFallbackWake(nextDeadline);
      }

      if (Animations().animationShutdown.load())
        break;
      if (wakeRequested) {
        if (Clock::now() < nextDeadline)
          continue;
      }

      bool blocked = false;
      doneWindows.clear();
      uint64_t now = AnimationNowMs();
      auto frameClock = Clock::now();
      const auto standardFrameDuration =
          std::chrono::duration_cast<Clock::duration>(
              std::chrono::duration<double>(1.0 / 60.0));
      bool updateStandardChannels =
          !hasSmoothScroll ||
          nextStandardDeadline.time_since_epoch().count() == 0 ||
          frameClock >= nextStandardDeadline;
      if (!hasSmoothScroll)
        nextStandardDeadline = frameClock + standardFrameDuration;
      else if (updateStandardChannels) {
        if (nextStandardDeadline.time_since_epoch().count() == 0) {
          nextStandardDeadline = frameClock + standardFrameDuration;
        } else {
          nextStandardDeadline +=
              standardFrameDuration *
              (1 + (frameClock - nextStandardDeadline) / standardFrameDuration);
        }
      }
      {
        std::lock_guard<std::mutex> lock(Animations().animMutex);
        for (auto &hwndEntry : Animations().animations) {
          bool changed = false;
          for (auto &channelEntry : hwndEntry.second) {
            AnimValue &anim = channelEntry.second;
            if (!anim.active)
              continue;
            bool smoothChannel =
                channelEntry.first == (int)AnimChannel::SmoothScroll;
            if (!smoothChannel && !updateStandardChannels)
              continue;
            double t =
                anim.durationMs == 0
                    ? 1.0
                    : (double)(now >= anim.startMs ? now - anim.startMs : 0) /
                          (double)anim.durationMs;
            if (t >= 1.0) {
              anim.current = anim.target;
              anim.active = false;
              changed = true;
              if (anim.closeOnDone)
                doneWindows.push_back({hwndEntry.first, anim.completionToken});
            } else {
              double eased =
                  channelEntry.first == (int)AnimChannel::Items ? t
                  : channelEntry.first == (int)AnimChannel::ThemeTransition
                      ? CubicBezierEase(t, 0.4, 0.0, 0.2, 1.0)
                  : channelEntry.first == (int)AnimChannel::SmoothScroll
                      ? CubicBezierEase(t, 0.22, 1.0, 0.36, 1.0)
                  : channelEntry.first == (int)AnimChannel::Close ||
                          anim.target < anim.start
                      ? CubicBezierEase(t, .4, 0, 1, 1)
                      : CubicBezierEase(t, .22, 1, .36, 1);
              anim.current = anim.start + (anim.target - anim.start) * eased;
              changed = true;
            }
          }
          if (!changed)
            continue;
          // Posting is asynchronous. Keep registration and post in the same
          // critical section as removal, never call a window procedure here.
          auto &pending = Animations().pendingAnimationTicks;
          HWND window = hwndEntry.first;
          if (!pending.insert(window).second) {
            blocked = true;
            if (DiagnosticsEnabled())
              ++metrics.merged;
          } else if (!PostMessageW(window, WM_APP_ANIMATION_TICK, 0, 0)) {
            pending.erase(window);
            if (DiagnosticsEnabled())
              ++metrics.failed;
          } else if (DiagnosticsEnabled()) {
            ++metrics.posted;
            RecordMaximum(metrics.peak, pending.size());
          }
        }
        for (const auto &completion : doneWindows)
          if (!PostMessageW(completion.first, WM_APP_ANIMATION_DONE, 0,
                            (LPARAM)completion.second) &&
              DiagnosticsEnabled())
            ++metrics.failed;
      }
      if (blocked) {
        healthy = 0;
        if (++overloaded >= 3) {
          metrics.cap = std::max(15, targetFps / 2);
          overloaded = 0;
        }
      } else {
        overloaded = 0;
        if (++healthy >= 12) {
          metrics.cap = std::min(360, metrics.cap.load() + 15);
          healthy = 0;
        }
      }
      nowClock = Clock::now();
      auto missed =
          std::max<int64_t>(0, (nowClock - nextDeadline) / frameDuration);
      if (DiagnosticsEnabled())
        metrics.missed.fetch_add(missed);
      nextDeadline += frameDuration * (1 + missed);
    }

    if (timer)
      CloseHandle(timer);
  });
}

void StopAnimationThread() {
  Animations().animationShutdown = true;
  SignalAnimationScheduler();
  if (Animations().animationThread.joinable())
    Animations().animationThread.join();
  if (Animations().animationWakeEvent) {
    CloseHandle(Animations().animationWakeEvent);
    Animations().animationWakeEvent = nullptr;
  }
}

uint32_t EffectiveAnimationDuration(AnimChannel channel, uint32_t durationMs) {
  if (Settings().animationLevel == AnimationLevel::Off)
    return 0;
  // Physical effects and elapsed-time scroll integrators must run to
  // completion.
  if (channel == AnimChannel::Effect || channel == AnimChannel::SmoothScroll ||
      channel == AnimChannel::ThemeTransition)
    return durationMs;
  if (Settings().animationLevel == AnimationLevel::Standard)
    return std::min<uint32_t>(durationMs, 160);
  return durationMs;
}

void StartAnimation(HWND hwnd, AnimChannel channel, double target,
                    uint32_t durationMs, bool closeOnDone,
                    UINT_PTR completionToken) {
  if (!hwnd)
    return;
  durationMs = EffectiveAnimationDuration(channel, durationMs);
  if (durationMs)
    EnsureAnimationThread();
  bool schedulerChanged = false;
  {
    std::lock_guard<std::mutex> lock(Animations().animMutex);
    AnimValue &anim = Animations().animations[hwnd][(int)channel];
    target = std::clamp(target, 0.0, 1.0);
    if (!closeOnDone && !anim.closeOnDone &&
        std::abs(anim.target - target) <= 0.001 &&
        (anim.active || std::abs(anim.current - target) <= 0.001)) {
      return;
    }
    anim.start = anim.current;
    anim.target = target;
    anim.startMs = AnimationNowMs();
    anim.durationMs = durationMs;
    anim.active = durationMs > 0 && std::abs(anim.target - anim.start) > 0.001;
    anim.closeOnDone = closeOnDone;
    anim.completionToken = completionToken;
    if (!anim.active)
      anim.current = anim.target;
    schedulerChanged = anim.active;
  }
  if (schedulerChanged)
    SignalAnimationScheduler();
  else {
    if (closeOnDone)
      PostMessageW(hwnd, WM_APP_ANIMATION_DONE, 0, (LPARAM)completionToken);
    InvalidateRect(hwnd, nullptr, FALSE);
  }
}

void RestartAnimation(HWND hwnd, AnimChannel channel, double target,
                      uint32_t durationMs) {
  if (!hwnd)
    return;
  durationMs = EffectiveAnimationDuration(channel, durationMs);
  if (durationMs)
    EnsureAnimationThread();
  {
    std::lock_guard<std::mutex> lock(Animations().animMutex);
    AnimValue &anim = Animations().animations[hwnd][(int)channel];
    anim.current = durationMs == 0 ? std::clamp(target, 0.0, 1.0) : 0.0;
    anim.start = 0.0;
    anim.target = std::clamp(target, 0.0, 1.0);
    anim.startMs = AnimationNowMs();
    anim.durationMs = durationMs;
    anim.active = durationMs > 0;
    anim.closeOnDone = false;
  }
  if (durationMs > 0)
    SignalAnimationScheduler();
  else
    InvalidateRect(hwnd, nullptr, FALSE);
}

double GetAnimationValue(HWND hwnd, AnimChannel channel, double fallback) {
  if (!hwnd)
    return fallback;
  std::lock_guard<std::mutex> lock(Animations().animMutex);
  auto hwndIt = Animations().animations.find(hwnd);
  if (hwndIt == Animations().animations.end())
    return fallback;
  auto channelIt = hwndIt->second.find((int)channel);
  if (channelIt == hwndIt->second.end())
    return fallback;
  return channelIt->second.current;
}

void RemoveAnimationState(HWND hwnd) {
  if (!hwnd)
    return;
  {
    std::lock_guard<std::mutex> lock(Animations().animMutex);
    Animations().animations.erase(hwnd);
    Animations().pendingAnimationTicks.erase(hwnd);
  }
  MSG old{};
  while (PeekMessageW(&old, hwnd, WM_APP_ANIMATION_TICK, WM_APP_ANIMATION_DONE,
                      PM_REMOVE)) {
    // PeekMessage returns WM_QUIT even when an application-message filter is
    // used.
    if (old.message == WM_QUIT) {
      PostQuitMessage((int)old.wParam);
      break;
    }
  }
  SignalAnimationScheduler();
}

void AcknowledgeAnimationTick(HWND hwnd) {
  if (DiagnosticsEnabled())
    ++Counters().ticks;
  if (!hwnd)
    return;
  std::lock_guard<std::mutex> lock(Animations().animMutex);
  Animations().pendingAnimationTicks.erase(hwnd);
}

void SettleAllAnimations() {
  std::vector<HWND> tick;
  std::vector<std::pair<HWND, UINT_PTR>> done;
  {
    std::lock_guard<std::mutex> lock(Animations().animMutex);
    for (auto &window : Animations().animations) {
      for (auto &channel : window.second) {
        auto &value = channel.second;
        if (value.active && value.closeOnDone)
          done.push_back({window.first, value.completionToken});
        value.current = value.target;
        value.active = false;
      }
      if (Animations().pendingAnimationTicks.insert(window.first).second)
        tick.push_back(window.first);
    }
  }
  for (auto &pair : Animations().buttonEffects) {
    pair.second.active = false;
    pair.second.particles.clear();
  }
  for (auto window : tick) {
    if (!PostMessageW(window, WM_APP_ANIMATION_TICK, 0, 0)) {
      std::lock_guard<std::mutex> lock(Animations().animMutex);
      Animations().pendingAnimationTicks.erase(window);
    } else if (DiagnosticsEnabled())
      ++Counters().posted;
  }
  for (auto completion : done)
    PostMessageW(completion.first, WM_APP_ANIMATION_DONE, 0,
                 (LPARAM)completion.second);
  SignalAnimationScheduler();
}

void CancelAnimationChannel(AnimChannel channel) {
  {
    std::lock_guard<std::mutex> lock(Animations().animMutex);
    for (auto &windowEntry : Animations().animations) {
      auto channelIt = windowEntry.second.find((int)channel);
      if (channelIt == windowEntry.second.end())
        continue;
      channelIt->second.current = channelIt->second.target;
      channelIt->second.active = false;
    }
  }
  SignalAnimationScheduler();
}

void StartWindowReveal(HWND hwnd, uint32_t durationMs) {
  if (!hwnd)
    return;
  RestartAnimation(hwnd, AnimChannel::Reveal, 1.0, durationMs);
  RestartAnimation(hwnd, AnimChannel::Items, 1.0, 360);
}

void BeginAnimatedClose(HWND hwnd, uint32_t durationMs) {
  if (!hwnd)
    return;
  if (Settings().animationLevel == AnimationLevel::Off) {
    DestroyWindow(hwnd);
    return;
  }
  EnableWindow(hwnd, FALSE);
  SetWindowLongPtrW(hwnd, GWL_EXSTYLE,
                    GetWindowLongPtrW(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
  SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
  StartAnimation(hwnd, AnimChannel::Close, 1, durationMs, true);
}

} // namespace attendance
