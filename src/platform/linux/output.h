#pragma once
#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>
namespace ptd {
// This adapter is only invoked after a deliberate global confirmation and focus validation.
class OutputPortal : public QObject {
    Q_OBJECT
  public:
    explicit OutputPortal(QObject *parent = nullptr);
    ~OutputPortal() override;
    bool authorized() const {
        return authorized_;
    }
    void authorize();
    void close();
    bool requestPaste();
  signals:
    void status(QString text);
  private slots:
    void response(uint code, const QVariantMap &results, const QDBusMessage &message);
    void sessionClosed(const QDBusMessage &message);

  private:
    void request(const QString &method, QVariantList args, QVariantMap options);
    enum class Step { Idle, Create, Select, Start, Ready };
    Step step_ = Step::Idle;
    bool authorized_ = false;
    QString expectedRequest_, session_;
};
} // namespace ptd
