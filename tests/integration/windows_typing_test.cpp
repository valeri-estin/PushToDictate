#include "platform/windows/edit.h"
#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QScopeGuard>
#include <cstdio>

namespace {
const auto sample = QStringLiteral("Grüße 世界");

LRESULT CALLBACK receive(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    static QString received;
    if (msg == WM_CHAR) {
        received += QChar(static_cast<ushort>(w));
        if (!sample.startsWith(received) || received == sample)
            PostQuitMessage(received == sample ? 0 : 1);
        return 0;
    }
    if (msg == WM_TIMER || msg == WM_CLOSE) {
        PostQuitMessage(2);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

int canvas() {
    WNDCLASSW cls{};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpfnWndProc = receive;
    cls.lpszClassName = L"Window Class";
    if (!RegisterClassW(&cls))
        return 3;
    HWND hwnd = CreateWindowExW(0, cls.lpszClassName, L"PTD isolated canvas", WS_OVERLAPPEDWINDOW, 50, 50,
                                400, 300, nullptr, nullptr, cls.hInstance, nullptr);
    if (!hwnd || !SetTimer(hwnd, 1, 15000, nullptr))
        return 4;
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return msg.message == WM_QUIT ? int(msg.wParam) : 5;
}
} // namespace

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::fprintf(stderr, "::error::Canvas check failed at line %d: %s\n", __LINE__, #expr);          \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (qEnvironmentVariableIntValue("PTD_CI_TYPING_TEST") != 1)
        return 1;
    if (app.arguments().contains("--canvas-child"))
        return canvas();
    ptd::windows::NativeEdit backend(true);
    CHECK(backend.watch());
    QProcess child;
    child.start(app.applicationFilePath(), QStringList{"--canvas-child"});
    CHECK(child.waitForStarted(3000));
    auto cleanup = qScopeGuard([&] {
        if (child.state() != QProcess::NotRunning) {
            child.kill();
            child.waitForFinished(2000);
        }
    });
    const auto pid = static_cast<DWORD>(child.processId());
    for (int i = 0; i < 100 && backend.focused().process != pid; ++i)
        Sleep(50);
    Sleep(200);
    CHECK(pid && backend.focused().process == pid);
    const auto apps = backend.runningApps();
    QString path;
    for (const auto &candidate : apps.keys())
        if (!candidate.compare(QDir::fromNativeSeparators(app.applicationFilePath()), Qt::CaseInsensitive))
            path = candidate;
    CHECK(!path.isEmpty());
    CHECK(backend.inspect().typingIdentity.isEmpty());
    backend.setGrants({{path, "stale"}});
    CHECK(backend.inspect().typingIdentity.isEmpty());
    backend.setGrants({{path, apps.value(path)}});
    auto target = backend.inspect();
    CHECK(target.process == pid && !target.typingIdentity.isEmpty());
    backend.setGrants({});
    CHECK(!backend.replace(target, sample));
    backend.setGrants({{path, apps.value(path)}});
    target = backend.inspect();
    CHECK(target.process == pid && !target.typingIdentity.isEmpty());
    CHECK(backend.replace(target, sample));
    CHECK(child.waitForFinished(5000) && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0);
    return 0;
}
