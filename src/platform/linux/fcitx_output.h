#pragma once
#include "fcitx/protocol.h"
#include "platform/linux/focus.h"
#include <QDBusServiceWatcher>
#include <QString>
namespace ptd {
struct DirectTarget {
    FocusKind kind = FocusKind::Unknown;
    QString ticket;
};
class FcitxOutput {
  public:
    FcitxOutput();
    ~FcitxOutput();
    bool authorize();
    void close();
    bool authorized() const;
    DirectTarget acquire() const;
    fcitx_protocol::CommitResult commit(const DirectTarget &target, const QString &text) const;
    void cancel(const DirectTarget &target) const;

  private:
    QString token_, tokenPath_, owner_;
    bool registered_ = false;
    QDBusServiceWatcher watcher_;
};
} // namespace ptd
