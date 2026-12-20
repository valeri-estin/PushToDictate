#include "web.h"
#include <QScopeGuard>
#include <chrono>
#include <future>
#include <qt_windows.h>
#include <semaphore>
#include <thread>
#include <uiautomationclient.h>

namespace ptd::windows {
namespace {
using namespace std::chrono_literals;

// All COM objects stay on the worker that acquired them.
template <class T> struct Com {
    T *ptr = nullptr;
    Com() = default;
    Com(const Com &) = delete;
    Com &operator=(const Com &) = delete;
    ~Com() {
        if (ptr)
            ptr->Release();
    }
    T *operator->() const {
        return ptr;
    }
    void **out() {
        return reinterpret_cast<void **>(&ptr);
    }
};

QList<int> runtimeId(IUIAutomationElement *element) {
    SAFEARRAY *ids = nullptr;
    if (element->GetRuntimeId(&ids) != S_OK || !ids)
        return {};
    auto cleanup = qScopeGuard([&] { SafeArrayDestroy(ids); });
    LONG low = 0, high = 0;
    VARTYPE type = VT_EMPTY;
    if (SafeArrayGetDim(ids) != 1 || SafeArrayGetVartype(ids, &type) != S_OK || type != VT_I4 ||
        SafeArrayGetLBound(ids, 1, &low) != S_OK || SafeArrayGetUBound(ids, 1, &high) != S_OK || low != 0 ||
        high < 0 || high >= 128)
        return {};
    QList<int> result;
    for (LONG i = 0; i <= high; ++i) {
        LONG part = 0;
        if (SafeArrayGetElement(ids, &i, &part) != S_OK)
            return {};
        result.append(part);
    }
    return result;
}

// Require web document ancestry and a link to this exact foreground window.
// Browser chrome (e.g. the address bar) must not qualify as a web input.
bool belongsToDocument(IUIAutomation *client, IUIAutomationElement *element, HWND window) {
    Com<IUIAutomationTreeWalker> walker;
    if (client->get_RawViewWalker(&walker.ptr) != S_OK || !walker.ptr)
        return false;
    bool document = false;
    Com<IUIAutomationElement> ancestor;
    for (int depth = 0; depth < 48; ++depth) {
        Com<IUIAutomationElement> parent;
        if (walker->GetParentElement(ancestor.ptr ? ancestor.ptr : element, &parent.ptr) != S_OK ||
            !parent.ptr)
            return false;
        CONTROLTYPEID type = 0;
        if (parent->get_CurrentControlType(&type) != S_OK)
            return false;
        document |= type == UIA_DocumentControlTypeId;
        UIA_HWND handle = nullptr;
        if (parent->get_CurrentNativeWindowHandle(&handle) == S_OK && handle) {
            const auto hwnd = static_cast<HWND>(handle);
            if (GetAncestor(hwnd, GA_ROOT) != window)
                return false;
            if (document)
                return true;
            if (hwnd == window)
                return false;
        }
        std::swap(ancestor.ptr, parent.ptr);
    }
    return false;
}

// ValuePattern replaces everything. Compare endpoints instead of reading any
// current value, selection, placeholder or surrounding text into the app.
bool emptyDocument(IUIAutomationElement *element) {
    Com<IUIAutomationTextPattern> pattern;
    Com<IUIAutomationTextRange> range;
    int difference = 1;
    return element->GetCurrentPatternAs(UIA_TextPatternId, __uuidof(IUIAutomationTextPattern),
                                        pattern.out()) == S_OK &&
           pattern.ptr && pattern->get_DocumentRange(&range.ptr) == S_OK && range.ptr &&
           range->CompareEndpoints(TextPatternRangeEndpoint_Start, range.ptr, TextPatternRangeEndpoint_End,
                                   &difference) == S_OK &&
           difference == 0;
}

std::optional<bool> isPassword(IUIAutomationElement *element) {
    VARIANT value{};
    auto clear = qScopeGuard([&] { VariantClear(&value); });
    if (element->GetCurrentPropertyValueEx(UIA_IsPasswordPropertyId, TRUE, &value) != S_OK ||
        value.vt != VT_BOOL)
        return {};
    return value.boolVal != VARIANT_FALSE;
}

WebField inspectElement(IUIAutomation *client, IUIAutomationElement *element, const EditTarget &host,
                        Com<IUIAutomationValuePattern> &value) {
    WebField field;
    field.password = isPassword(element);
    if (field.password != false)
        return field;
    BOOL flag = FALSE;
    int process = 0;
    CONTROLTYPEID type = 0;
    field.edit = element->get_CurrentControlType(&type) == S_OK && type == UIA_EditControlTypeId;
    field.focused = element->get_CurrentHasKeyboardFocus(&flag) == S_OK && flag;
    field.enabled = element->get_CurrentIsEnabled(&flag) == S_OK && flag;
    field.sameProcess =
        element->get_CurrentProcessId(&process) == S_OK && process > 0 && DWORD(process) == host.process;
    if (!field.edit || !field.focused || !field.enabled || !field.sameProcess)
        return field;
    field.runtimeId = runtimeId(element);
    field.inDocument = belongsToDocument(client, element, reinterpret_cast<HWND>(host.window));
    if (!field.inDocument || field.runtimeId.isEmpty())
        return field;
    field.writable = element->GetCurrentPatternAs(UIA_ValuePatternId, __uuidof(IUIAutomationValuePattern),
                                                  value.out()) == S_OK &&
                     value.ptr && value->get_CurrentIsReadOnly(&flag) == S_OK && !flag;
    field.empty = field.writable && emptyDocument(element);
    return field;
}

struct Exchange {
    std::promise<WebField> inspected;
    std::promise<QString> approval;
    std::promise<bool> delivered;
};

// Only the caller can release text, after checking the field identity and
// native focus generation. A late probe receives an empty response.
void run(const EditTarget &host, Exchange &channel) {
    Com<IUIAutomation> client;
    Com<IUIAutomationElement> element;
    Com<IUIAutomationValuePattern> value;
    if (CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation),
                         client.out()) != S_OK ||
        !client.ptr || client->GetFocusedElement(&element.ptr) != S_OK || !element.ptr) {
        channel.inspected.set_value({});
        return;
    }
    auto field = inspectElement(client.ptr, element.ptr, host, value);
    if (field.kind() == FocusKind::Editable) {
        BOOL focused = FALSE;
        field.password = isPassword(element.ptr);
        field.focused = element->get_CurrentHasKeyboardFocus(&focused) == S_OK && focused;
    }
    channel.inspected.set_value(field);
    if (host.runtimeId.isEmpty() || field.kind() != FocusKind::Editable || field.runtimeId != host.runtimeId)
        return;
    auto approval = channel.approval.get_future();
    const auto deadline = std::chrono::steady_clock::now() + 100ms;
    if (approval.wait_until(deadline) != std::future_status::ready)
        return;
    auto text = approval.get();
    if (text.isEmpty())
        return;
    BSTR content =
        SysAllocStringLen(reinterpret_cast<const wchar_t *>(text.utf16()), static_cast<UINT>(text.size()));
    if (!content)
        return;
    auto erase = qScopeGuard([&] {
        SecureZeroMemory(content, SysStringByteLen(content));
        SysFreeString(content);
    });
    channel.delivered.set_value(std::chrono::steady_clock::now() < deadline &&
                                value->SetValue(content) == S_OK);
}

std::shared_ptr<Exchange> start(const EditTarget &host) {
    static std::binary_semaphore slot(1);
    if (!slot.try_acquire_for(40ms))
        return {};
    auto channel = std::make_shared<Exchange>();
    try {
        std::thread([host, channel] {
            auto clear = qScopeGuard([] { slot.release(); });
            if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
                channel->inspected.set_value({});
                return;
            }
            auto uninit = qScopeGuard([] { CoUninitialize(); });
            run(host, *channel);
        }).detach();
    } catch (const std::system_error &) {
        slot.release();
        return {};
    }
    return channel;
}
} // namespace

WebField inspectWeb(const EditTarget &host) {
    const auto channel = start(host);
    if (!channel)
        return {};
    auto field = channel->inspected.get_future();
    return field.wait_for(400ms) == std::future_status::ready ? field.get() : WebField{};
}

bool writeWeb(const EditTarget &target, const QString &text, const std::function<bool()> &stillCurrent) {
    const auto channel = start(target);
    if (!channel)
        return false;
    auto field = channel->inspected.get_future();
    if (field.wait_for(400ms) != std::future_status::ready) {
        channel->approval.set_value({});
        return false;
    }
    const auto checked = field.get();
    if (checked.kind() != FocusKind::Editable || checked.runtimeId != target.runtimeId || !stillCurrent()) {
        channel->approval.set_value({});
        return false;
    }
    auto sent = channel->delivered.get_future();
    channel->approval.set_value(text);
    return sent.wait_for(400ms) == std::future_status::ready && sent.get();
}
} // namespace ptd::windows
