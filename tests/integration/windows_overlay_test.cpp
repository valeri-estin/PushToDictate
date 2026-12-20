#include "platform/windows/overlay.h"
#include <QApplication>
#include <QScopeGuard>
#include <cstdio>

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            std::fprintf(stderr, "::error::Failed at line %d: %s\n", __LINE__, #test);                       \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    using ptd::windows::Overlay;
    Overlay disabled(false);
    disabled.test();
    CHECK(!disabled.visible());
    Overlay overlay(true);
    CHECK(!overlay.visible());
    const auto foreground = GetForegroundWindow();
    overlay.test();
    CHECK(overlay.visible() && GetForegroundWindow() == foreground);
    const auto hwnd = overlay.handle();
    const auto flags = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    const auto required =
        WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    CHECK((flags & required) == required);
    RECT bounds{};
    CHECK(GetWindowRect(hwnd, &bounds));
    MONITORINFO screen{};
    screen.cbSize = sizeof(screen);
    CHECK(GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &screen));
    CHECK(bounds.top >= screen.rcWork.top && bounds.bottom <= screen.rcWork.bottom);
    CHECK(std::abs((bounds.left + bounds.right) - (screen.rcWork.left + screen.rcWork.right)) <= 1);
    overlay.hide();
    CHECK(!overlay.visible());
    // Test hit routing without moving the real pointer or synthesizing a click.
    HWND target =
        CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"BUTTON", L"", WS_POPUP,
                        bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
                        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(target);
    auto cleanup = qScopeGuard([&] { DestroyWindow(target); });
    ShowWindow(target, SW_SHOWNOACTIVATE);
    POINT middle{(bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2};
    CHECK(WindowFromPoint(middle) == target);
    overlay.record(0.65f, "00:01");
    CHECK(overlay.visible() && WindowFromPoint(middle) == target);
    overlay.record(0, "00:02");
    CHECK(overlay.handle() == hwnd && GetForegroundWindow() == foreground);
    overlay.processing();
    CHECK(overlay.visible() && GetForegroundWindow() == foreground && WindowFromPoint(middle) == target);
    overlay.shutdown();
    CHECK(!IsWindow(hwnd) && !overlay.visible());
    overlay.shutdown();
}
