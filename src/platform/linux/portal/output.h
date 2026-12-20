#pragma once
#include "platform/interfaces/desktop.h"
#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>
namespace ptd {
// Invoked after an explicit output test or verified focus and user-authorized output mode.
class OutputPortal final : public IPasteOutput {
    Q_OBJECT
  public:
    explicit OutputPortal(QObject *parent = nullptr);
    ~OutputPortal() override;
    QString id() const override {
        return "portal";
    }
    bool authorized() const override {
        return authorized_;
    }
    void authorize() override;
    void close() override;
    bool requestPaste() override;
  private slots:
    void response(uint code, const QVariantMap &results, const QDBusMessage &message);
    void sessionClosed(const QDBusMessage &message);
    void serviceOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);

  private:
    void request(const QString &method, QVariantList args, QVariantMap options);
    enum class Step { Idle, Create, Select, Start, Ready };
    Step step_ = Step::Idle;
    bool authorized_ = false;
    QString expectedRequest_, session_;
};
} // namespace ptd
