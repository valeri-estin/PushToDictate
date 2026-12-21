#include "platform/windows/output.h"
#include <cstdio>

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            std::fprintf(stderr, "Failed at line %d\n", __LINE__);                                           \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

using namespace ptd;
using namespace ptd::windows;
struct Backend final : EditBackend {
    EditTarget field{FocusKind::Editable, 1, 2, 3, 4, 5};
    bool available = true;
    int writes = 0;
    bool watch() override {
        return available;
    }
    void stop() override {}
    EditTarget inspect() const override {
        return field;
    }
    bool replace(const EditTarget &target, const QString &text) override {
        ++writes;
        return field == target && text == "Grüße";
    }
};
int main() {
    CHECK(typingText(u"Grüße 😀") == "Grüße 😀");
    CHECK(typingText(u"eins\r\nzwei\tdrei") == "eins zwei drei");
    CHECK(typingText(u"bad\x1b").isEmpty());
    CHECK(typingText(QString(4097, 'a')).isEmpty());
    CHECK(typingText(QString(1, QChar(0xd800))).isEmpty());
    Backend backend;
    DirectOutput output(backend);
    const QString text = "Grüße";
    CHECK(output.acquire().ticket.isEmpty());
    backend.available = false;
    CHECK(!output.authorize());
    backend.available = true;
    CHECK(output.authorize());
    auto first = output.acquire();
    CHECK(first.kind == FocusKind::Editable);
    backend.field.kind = FocusKind::Protected;
    CHECK(output.commit(first, text) == CommitResult::Protected);
    CHECK(output.acquire().kind == FocusKind::Protected);
    backend.field.kind = FocusKind::Unknown;
    CHECK(output.acquire().ticket.isEmpty());
    backend.field.kind = FocusKind::Editable;
    for (auto part : {&EditTarget::window, &EditTarget::control, &EditTarget::process, &EditTarget::thread,
                      &EditTarget::controlThread, &EditTarget::generation}) {
        auto ticket = output.acquire();
        ++(backend.field.*part);
        CHECK(output.commit(ticket, text) == CommitResult::Rejected);
        --(backend.field.*part);
        CHECK(output.commit(ticket, text) == CommitResult::Rejected);
    }
    backend.field.typingIdentity = "approved";
    auto app = output.acquire();
    backend.field.typingIdentity.clear();
    CHECK(output.commit(app, text) == CommitResult::Rejected);
    backend.field.runtimeId = {42, 3, 5};
    auto web = output.acquire();
    backend.field.runtimeId.last() = 6;
    CHECK(output.commit(web, text) == CommitResult::Rejected);
    web = output.acquire();
    backend.field.caret = {2, "original"};
    CHECK(output.commit(web, text) == CommitResult::Rejected);
    web = output.acquire();
    backend.field.caret.offset++;
    CHECK(output.commit(web, text) == CommitResult::Rejected);
    web = output.acquire();
    backend.field.caret.digest = "changed";
    CHECK(output.commit(web, text) == CommitResult::Rejected);
    web = output.acquire();
    backend.field.runtimeId.clear();
    CHECK(output.commit(web, text) == CommitResult::Rejected);
    auto stale = output.acquire();
    auto current = output.acquire();
    CHECK(output.commit(stale, text) == CommitResult::Rejected);
    output.cancel(current);
    CHECK(output.commit(current, text) == CommitResult::Rejected);
    current = output.acquire();
    output.close();
    CHECK(output.authorize() && output.commit(current, text) == CommitResult::Rejected);
    CHECK(output.commit(output.acquire(), QString(QChar(0))) == CommitResult::Rejected);
    CHECK(backend.writes == 0);
    current = output.acquire();
    CHECK(output.commit(current, text) == CommitResult::Requested);
    CHECK(output.commit(current, text) == CommitResult::Rejected);
    CHECK(backend.writes == 1);
}
