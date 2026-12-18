#pragma once
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>
#include <QVariantMap>
namespace ptd {
class Portal : public QObject {
    Q_OBJECT
  public:
    explicit Portal(QObject *parent = nullptr);
    ~Portal() override;
    bool available() const;
    bool bound() const {
        return bound_;
    }
    void bind(const QString &preferred);
    void close();
  signals:
    void pressed();
    void released();
    void confirmReleased();
    void cancelled();
    void lost();
    void status(QString text);
    void locked();
  private slots:
    void response(uint code, const QVariantMap &results, const QDBusMessage &message);
    void activated(const QDBusObjectPath &session, const QString &shortcut, qulonglong time,
                   const QVariantMap &options);
    void deactivated(const QDBusObjectPath &session, const QString &shortcut, qulonglong time,
                     const QVariantMap &options);
    void sessionClosed(const QDBusMessage &message);
    void screenLocked(bool active);

  private:
    void request(const QString &method, const QVariantList &arguments, const QString &token);
    QString expectedRequest_, session_, preferred_;
    bool bound_ = false, creating_ = false;
};
} // namespace ptd
