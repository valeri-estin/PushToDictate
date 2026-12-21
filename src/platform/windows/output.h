#pragma once
#include "platform/interfaces/desktop.h"
#include <QUuid>
#include <utility>

namespace ptd::windows {
// Send only printable UTF-16. Never synthesize Enter, Tab or shortcut keys.
inline QString typingText(QStringView text) {
    if (text.isEmpty() || text.size() > 4096 || !text.isValidUtf16())
        return {};
    QString result = text.toString();
    result.replace("\r\n", " ");
    for (auto &ch : result) {
        if (ch == '\n' || ch == '\r' || ch == '\t' || ch == QChar::LineSeparator ||
            ch == QChar::ParagraphSeparator)
            ch = ' ';
        else if (ch.category() == QChar::Other_Control)
            return {};
    }
    return result;
}
struct WebCaret {
    qsizetype offset = -1;
    QByteArray digest;
    bool valid() const {
        return offset >= 0 && !digest.isEmpty();
    }
    bool operator==(const WebCaret &) const = default;
};
struct EditTarget {
    FocusKind kind = FocusKind::Unknown;
    std::uint64_t window = 0, control = 0, process = 0, thread = 0, generation = 0;
    // Virtual fields share one native handle. Bind the entire UIA runtime ID.
    QList<int> runtimeId;
    WebCaret caret;
    QString reason;
    std::uint64_t controlThread = 0;
    QString typingIdentity;
    bool operator==(const EditTarget &) const = default;
};

class EditBackend {
  public:
    virtual ~EditBackend() = default;
    virtual bool watch() = 0;
    virtual void stop() = 0;
    virtual EditTarget inspect() const = 0;
    virtual bool replace(const EditTarget &, const QString &) = 0;
};

class DirectOutput final : public IDirectOutput {
    EditBackend &backend_;
    bool active_ = false;
    mutable EditTarget initial_;
    mutable QString ticket_;

  public:
    explicit DirectOutput(EditBackend &backend) : backend_(backend) {}
    ~DirectOutput() override {
        close();
    }
    QString id() const override {
        return "windows-direct";
    }
    bool authorized() const override {
        return active_;
    }
    bool authorize() override {
        close();
        active_ = backend_.watch();
        return active_;
    }
    void close() override {
        ticket_.clear();
        initial_ = {};
        if (active_)
            backend_.stop();
        active_ = false;
    }
    DirectTarget acquire() const override {
        ticket_.clear();
        if (!active_)
            return {};
        initial_ = backend_.inspect();
        if (initial_.kind == FocusKind::Editable)
            ticket_ = QUuid::createUuid().toString(QUuid::Id128);
        return {initial_.kind, ticket_, initial_.reason};
    }
    CommitResult commit(const DirectTarget &target, const QString &text) const override {
        if (!active_ || target.kind != FocusKind::Editable || ticket_.isEmpty() || target.ticket != ticket_)
            return CommitResult::Rejected;
        // Consume before calling external providers, including on failure or timeout.
        ticket_.clear();
        const auto initial = std::exchange(initial_, EditTarget{});
        if (text.isEmpty() || text.size() > 65536 || text.contains(QChar(0)))
            return CommitResult::Rejected;
        const auto now = backend_.inspect();
        if (now.kind == FocusKind::Protected)
            return CommitResult::Protected;
        if (now != initial || !backend_.replace(now, text))
            return CommitResult::Rejected;
        return CommitResult::Requested;
    }
    void cancel(const DirectTarget &target) const override {
        if (ticket_ == target.ticket) {
            ticket_.clear();
            initial_ = {};
        }
    }
};
} // namespace ptd::windows
