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

// UI Automation owns the source. Never retain field text in the target,
// application settings, logs or history.
struct Buffer {
    BSTR data = nullptr;
    Buffer() = default;
    Buffer(const Buffer &) = delete;
    Buffer &operator=(const Buffer &) = delete;
    explicit Buffer(QStringView text)
        : data(SysAllocStringLen(reinterpret_cast<const wchar_t *>(text.utf16()),
                                 static_cast<UINT>(text.size()))) {}
    ~Buffer() {
        if (data) {
            SecureZeroMemory(data, SysStringByteLen(data));
            SysFreeString(data);
        }
    }
    QStringView view() const {
        return QStringView(data, SysStringLen(data));
    }
};

constexpr auto startPoint = TextPatternRangeEndpoint_Start;
constexpr auto endPoint = TextPatternRangeEndpoint_End;

bool textRange(IUIAutomationElement *element, Com<IUIAutomationTextPattern> &pattern,
               Com<IUIAutomationTextRange> &range) {
    return element->GetCurrentPatternAs(UIA_TextPatternId, __uuidof(IUIAutomationTextPattern),
                                        pattern.out()) == S_OK &&
           pattern.ptr && pattern->get_DocumentRange(&range.ptr) == S_OK && range.ptr;
}

WebCaret readCaret(IUIAutomationElement *element, IUIAutomationValuePattern *value, Buffer &original) {
    if (value->get_CurrentValue(&original.data) != S_OK || original.view().size() > maxWebUnits)
        return {};
    // Chromium can expose a non-collapsed text range for an empty input.
    if (original.view().isEmpty())
        return webCaret(u"", 0);
    Com<IUIAutomationTextPattern> pattern;
    Com<IUIAutomationTextRange> prefix, suffix, selection;
    Com<IUIAutomationTextRangeArray> selections;
    int count = 0, width = 1;
    if (!textRange(element, pattern, prefix) || pattern->GetSelection(&selections.ptr) != S_OK ||
        !selections.ptr || selections->get_Length(&count) != S_OK || count != 1 ||
        selections->GetElement(0, &selection.ptr) != S_OK || !selection.ptr ||
        selection->CompareEndpoints(startPoint, selection.ptr, endPoint, &width) != S_OK || width != 0 ||
        prefix->Clone(&suffix.ptr) != S_OK || !suffix.ptr ||
        prefix->MoveEndpointByRange(endPoint, selection.ptr, startPoint) != S_OK ||
        suffix->MoveEndpointByRange(startPoint, selection.ptr, endPoint) != S_OK)
        return {};
    Buffer before, after;
    if (prefix->GetText(maxWebUnits + 1, &before.data) != S_OK ||
        suffix->GetText(maxWebUnits + 1, &after.data) != S_OK)
        return {};
    // Both representations must agree exactly, including newline conventions.
    const auto offset = before.view().size();
    if (offset > original.view().size() || original.view().left(offset) != before.view() ||
        original.view().mid(offset) != after.view())
        return {};
    return webCaret(original.view(), offset);
}

std::optional<bool> isPassword(IUIAutomationElement *element) {
    VARIANT value{};
    auto clear = qScopeGuard([&] { VariantClear(&value); });
    if (element->GetCurrentPropertyValueEx(UIA_IsPasswordPropertyId, TRUE, &value) != S_OK ||
        value.vt != VT_BOOL)
        return {};
    return value.boolVal != VARIANT_FALSE;
}

// A browser may implement FindText or only range movement. Validate the
// resulting prefix in both cases instead of equating UIA units with UTF-16.
bool positionCaret(IUIAutomationElement *element, QStringView expected, qsizetype offset, HWND window) {
    Com<IUIAutomationTextPattern> pattern;
    Com<IUIAutomationTextRange> document, prefix;
    Buffer needle(expected.left(offset));
    if (!needle.data || !textRange(element, pattern, document))
        return false;
    int origin = 1;
    auto endOfPrefix = [&](IUIAutomationTextRange *range) {
        Buffer found;
        BOOL focused = FALSE;
        return range->GetText(maxWebUnits + 1, &found.data) == S_OK &&
               found.view() == expected.left(offset) &&
               range->MoveEndpointByRange(startPoint, range, endPoint) == S_OK &&
               GetForegroundWindow() == window && element->get_CurrentHasKeyboardFocus(&focused) == S_OK &&
               focused && isPassword(element) == false && range->Select() == S_OK;
    };
    if (document->FindText(needle.data, FALSE, FALSE, &prefix.ptr) == S_OK && prefix.ptr &&
        prefix->CompareEndpoints(startPoint, document.ptr, startPoint, &origin) == S_OK && origin == 0)
        return endOfPrefix(prefix.ptr);
    int moved = 0;
    const int shift = static_cast<int>(offset - expected.size());
    if (shift &&
        (document->MoveEndpointByUnit(endPoint, TextUnit_Character, shift, &moved) != S_OK || moved != shift))
        return false;
    return endOfPrefix(document.ptr);
}

// A successful value request may be applied asynchronously. Only adjust the
// caret when the exact expected text is visible. Never repeat the write.
bool confirmInsertion(IUIAutomationElement *element, IUIAutomationValuePattern *value, QStringView expected,
                      qsizetype offset, HWND window) {
    for (int attempt = 0; attempt < 8; ++attempt) {
        BOOL focused = FALSE;
        if (GetForegroundWindow() != window || element->get_CurrentHasKeyboardFocus(&focused) != S_OK ||
            !focused || isPassword(element) != false)
            return false;
        Buffer actual;
        if (value->get_CurrentValue(&actual.data) != S_OK)
            return false;
        if (actual.view() == expected) {
            positionCaret(element, expected, offset, window);
            return true;
        }
        std::this_thread::sleep_for(10ms);
    }
    return false;
}

WebField inspectElement(IUIAutomation *client, IUIAutomationElement *element, const EditTarget &host,
                        Com<IUIAutomationValuePattern> &value, Buffer &original) {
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
    if (field.writable) {
        field.password = isPassword(element);
        if (field.password == false)
            field.caret = readCaret(element, value.ptr, original);
    }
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
    Buffer original;
    auto field = inspectElement(client.ptr, element.ptr, host, value, original);
    if (field.kind() == FocusKind::Editable) {
        BOOL focused = FALSE;
        field.password = isPassword(element.ptr);
        field.focused = element->get_CurrentHasKeyboardFocus(&focused) == S_OK && focused;
    }
    channel.inspected.set_value(field);
    if (host.runtimeId.isEmpty() || field.kind() != FocusKind::Editable ||
        field.runtimeId != host.runtimeId || field.caret != host.caret)
        return;
    auto approval = channel.approval.get_future();
    const auto deadline = std::chrono::steady_clock::now() + 100ms;
    if (approval.wait_until(deadline) != std::future_status::ready)
        return;
    auto text = approval.get();
    if (text.isEmpty())
        return;
    auto merged = webInsertion(host.caret, original.view(), text);
    if (merged.isNull()) {
        channel.delivered.set_value(false);
        return;
    }
    auto erase = qScopeGuard([&] { SecureZeroMemory(merged.data(), merged.size() * sizeof(QChar)); });
    Buffer content(merged);
    const auto window = reinterpret_cast<HWND>(host.window);
    const bool sent = content.data && std::chrono::steady_clock::now() < deadline &&
                      GetForegroundWindow() == window && value->SetValue(content.data) == S_OK;
    channel.delivered.set_value(
        sent && (original.view().isEmpty() ||
                 confirmInsertion(element.ptr, value.ptr, merged, host.caret.offset + text.size(), window)));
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
    if (checked.kind() != FocusKind::Editable || checked.runtimeId != target.runtimeId ||
        checked.caret != target.caret || !stillCurrent()) {
        channel->approval.set_value({});
        return false;
    }
    auto sent = channel->delivered.get_future();
    channel->approval.set_value(text);
    return sent.wait_for(400ms) == std::future_status::ready && sent.get();
}
} // namespace ptd::windows
