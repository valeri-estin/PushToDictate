#include "edit.h"
#include "typing.h"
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

// A RichEdit provider can expose a virtual focused element without a native
// handle. Require UI Automation to prove identity with the captured HWND.
bool matchesControl(IUIAutomation *client, IUIAutomationElement *element, HWND control) {
    UIA_HWND handle = nullptr;
    if (element->get_CurrentNativeWindowHandle(&handle) == S_OK && handle)
        return handle == control;
    IUIAutomationElement *native = nullptr;
    if (client->ElementFromHandle(control, &native) != S_OK || !native)
        return false;
    BOOL same = FALSE;
    const auto result = client->CompareElements(element, native, &same);
    native->Release();
    return result == S_OK && same;
}

FocusKind automationKind(HWND control, bool canvas) {
    IUIAutomation *client = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(IUIAutomation), reinterpret_cast<void **>(&client))))
        return FocusKind::Unknown;
    IUIAutomationElement *element = nullptr;
    FocusKind kind = FocusKind::Unknown;
    if (SUCCEEDED(client->GetFocusedElement(&element)) && element) {
        VARIANT password{};
        BOOL focused = FALSE, enabled = FALSE;
        const auto hr = element->GetCurrentPropertyValueEx(UIA_IsPasswordPropertyId, TRUE, &password);
        if (hr == S_OK && password.vt == VT_BOOL && password.boolVal != VARIANT_FALSE)
            kind = FocusKind::Protected;
        else if (canvas && hr == S_OK && (password.vt == VT_BOOL || password.vt == VT_UNKNOWN)) {
            // Only an eligible opaque root may lack IsPassword.
            // A separately exposed child (including an edit or dialog) is never eligible.
            CONTROLTYPEID type = 0;
            UIA_HWND handle = nullptr;
            int pid = 0;
            DWORD owner = 0;
            if (GetWindowThreadProcessId(control, &owner) && element->get_CurrentProcessId(&pid) == S_OK &&
                DWORD(pid) == owner && element->get_CurrentNativeWindowHandle(&handle) == S_OK &&
                handle == control && element->get_CurrentControlType(&type) == S_OK &&
                (type == UIA_WindowControlTypeId || type == UIA_PaneControlTypeId ||
                 type == UIA_CustomControlTypeId || type == UIA_DocumentControlTypeId) &&
                element->get_CurrentIsEnabled(&enabled) == S_OK && enabled)
                kind = FocusKind::Editable;
        } else if (!canvas && hr == S_OK && password.vt == VT_BOOL &&
                   matchesControl(client, element, control) &&
                   element->get_CurrentHasKeyboardFocus(&focused) == S_OK && focused &&
                   element->get_CurrentIsEnabled(&enabled) == S_OK && enabled)
            kind = FocusKind::Editable;
        VariantClear(&password);
        element->Release();
    }
    client->Release();
    return kind;
}

// A stalled third-party provider must not freeze the UI or accumulate workers.
// A late result has no access to the application, the ticket or any dictation.
FocusKind boundedProbe(HWND control, bool canvas = false) {
    static std::atomic_flag running;
    if (running.test_and_set())
        return FocusKind::Unknown;
    std::promise<FocusKind> promise;
    auto result = promise.get_future();
    try {
        std::thread([control, canvas, reply = std::move(promise)]() mutable {
            auto kind = FocusKind::Unknown;
            if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
                kind = automationKind(control, canvas);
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
    if (type != "edit" && type != "richedit20w" && type != "richedit50w" && type != "richeditd2dpt" &&
        type != "richeditd2d")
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
    if (text.isEmpty() || nativeKind(control) != FocusKind::Editable || !stillCurrent())
        return false;
    // Inspect only offsets and length. Do not copy the destination document.
    struct Range {
        DWORD start = MAXDWORD, end = MAXDWORD;
        DWORD_PTR length = 0;
    };
    DWORD_PTR ignored = 0;
    const auto read = [&](Range &range) {
        return send(control, EM_GETSEL, reinterpret_cast<WPARAM>(&range.start),
                    reinterpret_cast<LPARAM>(&range.end), ignored) &&
               range.start <= range.end && range.end != MAXDWORD &&
               send(control, WM_GETTEXTLENGTH, 0, 0, range.length) && range.end <= range.length;
    };
    // Standard Edit uses CRLF. RichEdit counts each paragraph mark as one character.
    const bool plain =
        className(reinterpret_cast<std::uintptr_t>(control)).compare("Edit", Qt::CaseInsensitive) == 0;
    QString inserted = text;
    inserted.replace("\r\n", "\n").replace('\r', '\n');
    inserted.replace("\n", plain ? "\r\n" : "\r");
    Range before, after;
    if (!read(before) || nativeKind(control) != FocusKind::Editable || !stillCurrent() ||
        !send(control, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(inserted.utf16()), ignored))
        return false;
    if (!stillCurrent() || nativeKind(control) != FocusKind::Editable || !read(after) ||
        after.start != after.end || after.start != before.start + inserted.size() ||
        (plain && after.length != before.length - (before.end - before.start) + inserted.size()) ||
        !stillCurrent())
        return false;
    send(control, EM_SCROLLCARET, 0, 0, ignored);
    return true;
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
        GetAncestor(info.hwndFocus, GA_ROOT) != window || !IsWindowVisible(info.hwndFocus))
        return {};
    DWORD owner = 0;
    const DWORD controlThread = GetWindowThreadProcessId(info.hwndFocus, &owner);
    if (!controlThread || owner != process)
        return {};
    // A hosted editor may run on another attached UI thread. Both input
    // queues must agree on the exact active window and focused child.
    if (controlThread != thread) {
        GUITHREADINFO child{};
        child.cbSize = sizeof(child);
        if (!GetGUIThreadInfo(controlThread, &child) || child.hwndActive != window ||
            child.hwndFocus != info.hwndFocus ||
            child.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE))
            return {};
    }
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
            generation,
            {},
            {},
            {},
            controlThread};
}
EditTarget NativeEdit::inspect() const {
    if (!watching_)
        return {};
    auto target = focused();
    if (browser(target)) {
        const auto field = inspectWeb(target);
        if (field.kind() == FocusKind::Protected)
            return {FocusKind::Protected};
        if (field.kind() != FocusKind::Editable) {
            target.reason =
                !field.inDocument
                    ? QObject::tr("Klicke in ein normales Textfeld auf der Webseite. Die Adressleiste wird "
                                  "nicht unterstützt.")
                    : QObject::tr(
                          "Webfeld nicht eindeutig bearbeitbar. Teste ein leeres Textfeld ohne Markierung.");
            return target;
        }
        if (focused() != target || !watching_)
            return {};
        target.runtimeId = field.runtimeId;
        target.caret = field.caret;
        target.kind = FocusKind::Editable;
        return target;
    }
    const auto identity = eligibleCanvas(target, exclusions_);
    if (!identity.isEmpty()) {
        const auto kind = boundedProbe(reinterpret_cast<HWND>(target.control), true);
        if (kind == FocusKind::Protected)
            return {kind};
        if (kind != FocusKind::Editable || !watching_ || focused() != target)
            return {};
        target.kind = kind;
        target.typingIdentity = identity;
        return target;
    }
    if (target.kind != FocusKind::Editable) {
        if (target.kind == FocusKind::Unknown && target.control == target.window && target.window &&
            className(target.window) == "Window Class")
            target.reason =
                QObject::tr("SendInput nicht verfügbar. Prüfe die Ausschlussliste unter Textausgabe.");
        else if (target.kind == FocusKind::Unknown && target.control)
            target.reason = QObject::tr(
                "Kein beschreibbares Windows-Textfeld. Klicke in den Textbereich eines neuen Editor-Tabs.");
        return target;
    }
    auto kind = boundedProbe(reinterpret_cast<HWND>(target.control));
    if (kind == FocusKind::Protected)
        return {kind};
    auto current = focused();
    if (current.kind == FocusKind::Protected)
        return current;
    if (current != target) {
        EditTarget failed;
        failed.reason =
            QObject::tr("Fokus während der Feldprüfung geändert. Warte kurz und starte den Test erneut.");
        return failed;
    }
    if (kind != FocusKind::Editable) {
        target.kind = FocusKind::Unknown;
        target.reason = QObject::tr("Windows konnte Feldidentität oder Passwortschutz nicht bestätigen. "
                                    "Teste ein normales Webseiten-Textfeld.");
    }
    return target;
}
bool NativeEdit::replace(const EditTarget &target, const QString &text) {
    if (!watching_ || target.kind != FocusKind::Editable)
        return false;
    if (!target.typingIdentity.isEmpty()) {
        auto host = target;
        host.kind = FocusKind::Unknown;
        host.typingIdentity.clear();
        return typeUnicode(text, [&] {
            return watching_ && focused() == host &&
                   eligibleCanvas(host, exclusions_) == target.typingIdentity &&
                   boundedProbe(reinterpret_cast<HWND>(host.control), true) == FocusKind::Editable &&
                   watching_ && focused() == host;
        });
    }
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
