#pragma once
#include "animation/metrics.h"
#include "ui/settings_internal.h"
#include "ui/theme.h"
#include "ui/title_bar.h"

static void Pump213(unsigned duration) {
  auto until = AnimationNowMs() + duration;
  do {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      Check(msg.message != WM_QUIT, "unexpected quit in test");
      ObserveMessage(msg);
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    auto now = AnimationNowMs();
    if (now >= until)
      break;
    MsgWaitForMultipleObjectsEx(0, nullptr, (DWORD)(until - now), QS_ALLINPUT,
                                MWMO_INPUTAVAILABLE);
  } while (true);
}
static LRESULT CALLBACK SlowFrame(HWND window, UINT message, WPARAM wp,
                                  LPARAM lp, UINT_PTR, DWORD_PTR delay) {
  if (message == WM_PAINT) {
    RemoveWindowSubclass(window, SlowFrame, 213);
    std::this_thread::sleep_for(std::chrono::milliseconds(delay));
  }
  return DefSubclassProc(window, message, wp, lp);
}

void TestMaintenance213(HWND root) {
  std::string partial = "prior";
  Check(!Base64Decode("QUJD!AAA", partial) && partial.empty(),
        "invalid payload cannot expose prefix");
  StopAnimationThread();
  Settings().animationLevel = AnimationLevel::Off;
  RestartAnimation(root, AnimChannel::Reveal, 1, 100);
  Check(!Animations().animationThread.joinable() &&
            GetAnimationValue(root, AnimChannel::Reveal) == 1,
        "off is synchronous");
  ApplyWindowOpacity(root, 100);
  ApplyWindowOpacity(root, 255);
  Check(!(GetWindowLongPtrW(root, GWL_EXSTYLE) & WS_EX_LAYERED),
        "fade releases layered style");
  Settings().animationLevel = AnimationLevel::Advanced;
  ShowWindow(root, SW_SHOWNOACTIVATE);
  Pump213(50);
  for (unsigned delay : {50u, 100u, 500u}) {
    RemoveAnimationState(root);
    RestartAnimation(root, AnimChannel::Reveal, 1, 220);
    // An HWND filter also includes its descendants. Drain their independent
    // ticks normally and leave the first main-window update queued.
    MSG tick{};
    auto deadline=AnimationNowMs()+1000;
    while(AnimationNowMs()<deadline){
      if(PeekMessageW(&tick,root,WM_APP_ANIMATION_TICK,WM_APP_ANIMATION_TICK,PM_NOREMOVE)){
        if(tick.hwnd==root)break;
        if(PeekMessageW(&tick,root,WM_APP_ANIMATION_TICK,WM_APP_ANIMATION_TICK,PM_REMOVE))
          DispatchMessageW(&tick);
      } else Sleep(1);
    }
    Check(tick.hwnd==root && tick.message==WM_APP_ANIMATION_TICK,"main tick queued before injected delay");
    Check(SetWindowSubclass(root, SlowFrame, 213, delay)!=FALSE,"install slow frame");
    auto start=PerformanceNowUs();
    InvalidateRect(root, nullptr, FALSE);
    SendMessageW(root,WM_PAINT,0,0);
    auto elapsed=PerformanceNowUs()-start;
    unsigned count=0;
    while(PeekMessageW(&tick,root,WM_APP_ANIMATION_TICK,WM_APP_ANIMATION_TICK,PM_REMOVE)){
      if(tick.hwnd==root)++count;
      else DispatchMessageW(&tick);
    }
    std::cout<<"delay_us="<<elapsed<<" main_ticks="<<count<<std::endl;
    Check(elapsed+2000>=1000ull*delay && count==1,"one pending main frame during a slow paint");
    AcknowledgeAnimationTick(root);
    Pump213(320);
    Check(GetAnimationValue(root, AnimChannel::Reveal) == 1,
          "settles after slow paint");
    std::cout << "slow paint " << delay << "ms pending=" << count
              << " settled\n";
  }
  wchar_t flag[2]{};
  if (GetEnvironmentVariableW(L"ATTENDANCEAPP_STRESS", flag, 2) != 1 ||
      flag[0] != L'1')
    return;
  auto &metrics = Counters();
  auto phase = [&](const char *name, unsigned duration, auto work) {
    auto start = AnimationNowMs();
    auto layouts = metrics.layouts, us = metrics.layoutUs,
         paints = metrics.paints, cost = metrics.paintUs;
    auto ticks = metrics.ticks;
    metrics.input.fill(0);
    metrics.delay.fill(0);
    int i = 0;
    while (AnimationNowMs() - start < duration)
      work(i++);
    std::cout << "phase " << name << " elapsed_ms=" << AnimationNowMs() - start
              << " operations=" << i << " layouts=" << metrics.layouts - layouts
              << " layout_us=" << metrics.layoutUs - us
              << " paints=" << metrics.paints - paints
              << " paint_us=" << metrics.paintUs - cost
              << " ticks=" << metrics.ticks - ticks << "\n"
              << PerformanceReport(Settings().scrollAnimationFps.load())
              << std::flush;
  };
  for (int i = 0; i < 100; ++i)
    TestSharedComboPopup(Ui().courseCombo, false);
  std::cout << "100 menu cycles completed\n";
  uint64_t activePaints = 0, activeUs = 0;
  for (int i = 0; i < 30; ++i) {
    ShowWindow(root, SW_SHOWMINNOACTIVE);
    Pump213(20);
    ShowWindow(root, SW_SHOWNOACTIVATE);
    Pump213(20);
    Check(!IsIconic(root), "restore");
    auto count = metrics.mainPaints;
    auto start = PerformanceNowUs();
    BeginThemeTransition(i % 2 ? UiTheme::Dark : UiTheme::Light);
    do {
      Pump213(5);
    } while (Ui().themeTransition.active &&
             PerformanceNowUs() - start < 1000000);
    activePaints += metrics.mainPaints - count;
    activeUs += PerformanceNowUs() - start;
    Pump213(60);
    Check(!Ui().themeTransition.active, "theme settled");
  }
  std::cout << "30 restore and theme cycles completed main_paints="
            << activePaints << " active_us=" << activeUs << "\n";
  SendMessageW(root, WM_ENTERSIZEMOVE, 0, 0);
  auto initial = metrics.layouts;
  phase("move", 30000, [&](int i) {
    SetWindowPos(root, nullptr, -24000 + i % 500, -24000, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    PostMessageW(root, WM_MOUSEMOVE, 0, MAKELPARAM(i % 500, 12));
    Pump213(8);
  });
  SendMessageW(root, WM_EXITSIZEMOVE, 0, 0);
  Check(metrics.layouts == initial, "move does not rearrange controls");
  SendMessageW(root, WM_ENTERSIZEMOVE, 0, 0);
  phase("resize", 30000, [&](int i) {
    SetWindowPos(root, nullptr, 0, 0, 1100 + abs(i % 800 - 400),
                 700 + abs(i % 400 - 200),
                 SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
    PostMessageW(root, WM_MOUSEMOVE, 0, MAKELPARAM(i % 500, 12));
    Pump213(5);
  });
  SendMessageW(root, WM_EXITSIZEMOVE, 0, 0);
  Check(!Ui().liveResizing, "resize finished");
  auto settings = EnsureSettingsWindowCreated();
  Check(settings != nullptr, "stress settings");
  SetWindowPos(settings, nullptr, -24000, -24000, 640, 520,
               SWP_NOZORDER | SWP_NOACTIVATE);
  Settings().smoothScrollingEnabled = true;
  ShowSettingsWindow();
  Pump213(600);
  Check(!(GetWindowLongPtrW(settings, GWL_EXSTYLE) & WS_EX_LAYERED),
        "settings opacity restored");
  int shifts = 0, previousY = Ui().settingsScrollY;
  phase("scroll", 60000, [&](int i) {
    PostMessageW(settings, WM_MOUSEWHEEL, MAKEWPARAM(0, i % 20 < 10 ? -40 : 40),
                 0);
    Pump213(15);
    if (previousY != Ui().settingsScrollY)
      ++shifts;
    previousY = Ui().settingsScrollY;
  });
  std::cout << "distinct scroll samples=" << shifts << "\n";
  Check(shifts > 100, "scroll actually moves");
  Pump213(500);
  Check(!Ui().settingsScrollStartMs &&
            Ui().settingsScrollY == (int)Ui().settingsScrollTarget,
        "no catch-up");
  HideSettingsWindow();
  Pump213(450);
  DestroyWindow(settings);
  Pump213(500);
  auto before = metrics.wakes.load();
  std::cout << PerformanceReport(Settings().scrollAnimationFps.load());
  phase("idle", 60000, [](int) { Pump213(60000); });
  std::cout << "idle scheduler returns=" << metrics.wakes.load() - before
            << "\n";
}
