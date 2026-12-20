#include "platform/windows/web.h"
#include <cstdio>
#define CHECK(v)                                                                                             \
    do {                                                                                                     \
        if (!(v)) {                                                                                          \
            std::fprintf(stderr, "Failed at line %d\n", __LINE__);                                           \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

using namespace ptd;
using namespace ptd::windows;
int main() {
    CHECK(webHost("Chrome_WidgetWin_1", "Chrome_RenderWidgetHostHWND"));
    CHECK(webHost("Chrome_WidgetWin_1", "Chrome_WidgetWin_1"));
    CHECK(webHost("MozillaWindowClass", "MozillaWindowClass"));
    CHECK(!webHost("Chrome_WidgetWin_1", "Edit"));
    CHECK(!webHost("Other", "Chrome_RenderWidgetHostHWND"));
    WebField field;
    CHECK(field.kind() == FocusKind::Unknown);
    field.password = false;
    field.edit = field.focused = field.enabled = field.inDocument = field.sameProcess = field.writable = true;
    field.caret = webCaret(u"", 0);
    field.runtimeId = {42, 23, 1};
    CHECK(field.kind() == FocusKind::Editable);
    for (auto property : {&WebField::edit, &WebField::focused, &WebField::enabled, &WebField::inDocument,
                          &WebField::sameProcess, &WebField::writable}) {
        auto unsafe = field;
        unsafe.*property = false;
        CHECK(unsafe.kind() == FocusKind::Unknown);
    }
    field.caret = {};
    CHECK(field.kind() == FocusKind::Unknown);
    const QString original = "A😀BC";
    field.caret = webCaret(original, 3);
    CHECK(field.kind() == FocusKind::Editable);
    CHECK(webInsertion(field.caret, original, u"Grüße") == "A😀GrüßeBC");
    CHECK(webInsertion(webCaret(original, 0), original, u"X") == "XA😀BC");
    CHECK(webInsertion(webCaret(original, 5), original, u"X") == "A😀BCX");
    CHECK(webInsertion(field.caret, u"A😀BD", u"X").isNull());
    CHECK(webInsertion(field.caret, original, u"").isNull());
    CHECK(!webCaret(original, 2).valid());
    CHECK(!webCaret(original, -1).valid());
    CHECK(!webCaret(original, 6).valid());
    CHECK(!webCaret(QString(65537, 'a'), 0).valid());
    field.password.reset();
    CHECK(field.kind() == FocusKind::Unknown);
    field.password = true;
    CHECK(field.kind() == FocusKind::Protected);
    field.password = false;
    field.runtimeId.clear();
    CHECK(field.kind() == FocusKind::Unknown);
}
