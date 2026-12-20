#include "edit.h"
#include "web.h"
#include <chrono>
#include <future>
#include <uiautomationclient.h>

namespace ptd::windows {
namespace {
// Out-of-context hooks run on their installing thread. Count changes even when
// the GUI is waiting for an accessibility provider or focus returns to A.
thread_local std::atomic_uint64_t *epoch = nullptr;
void CALLBACK changed(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    if (epoch)
        ++*epoch;
}

QString className(std::uint64_t id) {
    wchar_t name[128]{};
    if (!GetClassNameW(reinterpret_cast<HWND>(id), name, 128))
        return {};
    return QString::fromWCharArray(name);
}

bool browser(const EditTarget &host) {
    return host.kind == FocusKind::Unknown && host.window && host.control &&
           webHost(className(host.window), className(host.control));
}

FocusKind automationKind(HWND control) {
    IUIAutomation *client = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(IUIAutomation), reinterpret_cast<void **>(&client))))
        return FocusKind::Unknown;
    IUIAutomationElement *element = nullptr;
    FocusKind kind = FocusKind::Unknown;
    if (SUCCEEDED(client->GetFocusedElement(&element)) && element) {
        VARIANT password{};
        UIA_HWND handle = nullptr;
        BOOL focused = FALSE, enabled = FALSE;
        // Do not accept the provider's default false when IsPassword is unsupported.
        if (element->GetCurrentPropertyValueEx(UIA_IsPasswordPropertyId, TRUE, &password) == S_OK &&
            password.vt == VT_BOOL) {
            if (password.boolVal != VARIANT_FALSE)
                kind = FocusKind::Protected;
            else if (element->get_CurrentNativeWindowHandle(&handle) == S_OK && handle == control &&
                     element->get_CurrentHasKeyboardFocus(&focused) == S_OK && focused &&
                     element->get_CurrentIsEnabled(&enabled) == S_OK && enabled)
                kind = FocusKind::Editable;
        }
        VariantClear(&password);
        element->Release();
    }
    client->Release();
    return kind;
}

// A stalled third-party provider must not freeze the UI or accumulate workers.
// A late result has no access to the application, the ticket or any dictation.
FocusKind boundedProbe(HWND control) {
    static std::atomic_flag running;
    if (running.test_and_set())
        return FocusKind::Unknown;
    std::promise<FocusKind> promise;
    auto result = promise.get_future();
    try {
        std::thread([control, reply = std::move(promise)]() mutable {
            auto kind = FocusKind::Unknown;
            if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
                kind = automationKind(control);
                CoUninitialize();
            }
            running.clear();
            reply.set_value(kind);
        }).detach();
    } catch (const std::system_error &) {
        running.clear();
        return FocusKind::Unknown;
    }
    return result.wait_for(std::chrono::milliseconds(400)) == std::future_status::ready ? result.get()
                                                                                        : FocusKind::Unknown;
}

bool send(HWND control, UINT message, WPARAM param, LPARAM data, DWORD_PTR &result) {
    return SendMessageTimeoutW(control, message, param, data,
                               SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 150, &result) != 0;
}
} // namespace

FocusKind nativeKind(HWND control) {
    wchar_t name[64]{};
    if (!GetClassNameW(control, name, 64) || !IsWindowUnicode(control))
        return FocusKind::Unknown;
    const auto type = QString::fromWCharArray(name).toLower();
    if (type != "edit" && type != "richedit20w" && type != "richedit50w" && type != "richeditd2dpt")
        return FocusKind::Unknown;
    const auto style = GetWindowLongPtrW(control, GWL_STYLE);
    if (style & ES_PASSWORD)
        return FocusKind::Protected;
    DWORD_PTR mask = 0;
    if (!style || !send(control, EM_GETPASSWORDCHAR, 0, 0, mask))
        return FocusKind::Unknown;
    if (mask)
        return FocusKind::Protected;
    if ((style & ES_READONLY) || !IsWindowEnabled(control))
        return FocusKind::Unknown;
    return FocusKind::Editable;
}

bool insertNative(HWND control, const QString &text, const std::function<bool()> &stillCurrent) {
    if (nativeKind(control) != FocusKind::Editable || !stillCurrent())
        return false;
    DWORD_PTR ignored = 0;
    return send(control, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(text.utf16()), ignored);
}

bool NativeEdit::watch() {
    if (!allowed_)
        return false;
    stop();
    std::promise<bool> ready;
    auto id = ready.get_future();
    try {
        watcher_ = std::jthread([this, started = std::move(ready)](std::stop_token stop) mutable {
            epoch = &generation_;
            MSG msg{};
            PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
            auto foreground = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
                                              changed, 0, 0, WINEVENT_OUTOFCONTEXT);
            auto focus = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, nullptr, changed, 0, 0,
                                         WINEVENT_OUTOFCONTEXT);
            const bool ok = foreground && focus;
            watching_ = ok;
            started.set_value(ok);
            while (ok && !stop.stop_requested()) {
                const auto wait =
                    MsgWaitForMultipleObjectsEx(0, nullptr, 50, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                if (wait == WAIT_FAILED)
                    break;
                if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    if (msg.message == WM_QUIT)
                        break;
                    DispatchMessageW(&msg);
                }
            }
            watching_ = false;
            ++generation_;
            if (focus)
                UnhookWinEvent(focus);
            if (foreground)
                UnhookWinEvent(foreground);
            epoch = nullptr;
        });
    } catch (const std::system_error &) {
        return false;
    }
    if (!id.get())
        watcher_.join();
    return watching_;
}
void NativeEdit::stop() {
    if (watcher_.joinable()) {
        watcher_.request_stop();
        watcher_.join();
    }
    ++generation_;
}
EditTarget NativeEdit::focused() const {
    if (!allowed_)
        return {};
    const auto generation = generation_.load();
    HWND window = GetForegroundWindow();
    DWORD process = 0;
    DWORD thread = GetWindowThreadProcessId(window, &process);
    GUITHREADINFO info{};
    info.cbSize = sizeof(info);
    if (!window || !thread || !process || process == GetCurrentProcessId() ||
        !GetGUIThreadInfo(thread, &info) || info.hwndActive != window || !info.hwndFocus ||
        info.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE) ||
        GetAncestor(info.hwndFocus, GA_ROOT) != window || !IsWindowVisible(info.hwndFocus) ||
        GetWindowThreadProcessId(info.hwndFocus, nullptr) != thread)
        return {};
    auto kind = nativeKind(info.hwndFocus);
    GUITHREADINFO latest{};
    latest.cbSize = sizeof(latest);
    if (!GetGUIThreadInfo(thread, &latest) || latest.hwndFocus != info.hwndFocus ||
        latest.hwndActive != window || GetForegroundWindow() != window || generation != generation_.load())
        return {};
    return {kind,
            reinterpret_cast<std::uintptr_t>(window),
            reinterpret_cast<std::uintptr_t>(info.hwndFocus),
            process,
            thread,
            generation};
}
EditTarget NativeEdit::inspect() const {
    if (!watching_)
        return {};
    auto target = focused();
    if (browser(target)) {
        const auto field = inspectWeb(target);
        if (field.kind() == FocusKind::Protected)
            return {FocusKind::Protected};
        if (field.kind() != FocusKind::Editable || focused() != target || !watching_)
            return {};
        target.runtimeId = field.runtimeId;
        target.caret = field.caret;
        target.kind = FocusKind::Editable;
        return target;
    }
    if (target.kind != FocusKind::Editable)
        return target;
    auto kind = boundedProbe(reinterpret_cast<HWND>(target.control));
    if (kind == FocusKind::Protected)
        return {kind};
    auto current = focused();
    if (current.kind == FocusKind::Protected)
        return current;
    return kind == FocusKind::Editable && current == target ? target : EditTarget{};
}
bool NativeEdit::replace(const EditTarget &target, const QString &text) {
    if (!watching_ || target.kind != FocusKind::Editable)
        return false;
    if (!target.runtimeId.isEmpty()) {
        auto host = target;
        host.runtimeId.clear();
        host.caret = {};
        host.kind = FocusKind::Unknown;
        return writeWeb(target, text, [&] {
            return browser(host) && focused() == host && watching_ && generation_.load() == target.generation;
        });
    }
    // Address only the captured control. Never send input to the active desktop.
    return insertNative(reinterpret_cast<HWND>(target.control), text, [&] {
        return focused() == target && watching_ && generation_.load() == target.generation;
    });
}
} // namespace ptd::windows
