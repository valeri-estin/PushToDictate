#pragma once
#include "platform/interfaces/desktop.h"
#include "protocol.h"
#include <QDBusServiceWatcher>
#include <QString>
namespace ptd {
class FcitxOutput final : public IDirectOutput {
  public:
    FcitxOutput();
    ~FcitxOutput();
    QString id() const override {
        return "fcitx";
    }
    bool authorize() override;
    void close() override;
    bool authorized() const override;
    DirectTarget acquire() const override;
    fcitx_protocol::CommitResult commit(const DirectTarget &target, const QString &text) const override;
    void cancel(const DirectTarget &target) const override;

  private:
    QString token_, tokenPath_, owner_;
    bool registered_ = false;
    QDBusServiceWatcher watcher_;
};
} // namespace ptd
