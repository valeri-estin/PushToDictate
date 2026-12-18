#pragma once
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>
#include <QVariantMap>
#include <optional>
namespace ptd {
class Portal : public QObject {
    Q_OBJECT
  public:
    explicit Portal(QObject *parent = nullptr);
    ~Portal() override;
    bool available() const;
    bool bound() const {
        return live_ && !dictation_.isEmpty();
    }
    bool pending() const {
        return requestKind_ != RequestKind::None || closing_;
    }
    QString dictationShortcut() const {
        return dictation_;
    }
    QString confirmationShortcut() const {
        return confirmation_;
    }
    void bind();    // Open the desktop's own shortcut configuration.
    void restore(); // Attach to existing assignments without opening configuration.
    void close();
  signals:
    void pressed();
    void released();
    void confirmReleased();
    void lost();
    void assignmentsChanged(QString dictation, QString confirmation);
    void connectionChanged();
    void status(QString text);
    void locked();
  private slots:
    void response(uint code, const QVariantMap &results, const QDBusMessage &message);
    void shortcutsChanged(const QDBusMessage &message);
    void activated(const QDBusObjectPath &session, const QString &shortcut, qulonglong time,
                   const QVariantMap &options);
    void deactivated(const QDBusObjectPath &session, const QString &shortcut, qulonglong time,
                     const QVariantMap &options);
    void sessionClosed(const QDBusMessage &message);
    void screenLocked(bool active);
    void serviceOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);

  private:
    enum class RequestKind { None, Create, List, Bind };
    void open(bool configure);
    void startSession(bool configure);
    void request(RequestKind kind, const QString &method, const QVariantList &arguments,
                 const QString &token);
    void updateAssignments(const QVariant &shortcuts);
    void describeAssignments();
    void closeAndReopen(bool configure);
    QString expectedRequest_, session_, dictation_, confirmation_;
    QVariant pendingAssignments_;
    RequestKind requestKind_ = RequestKind::None;
    std::optional<bool> reopenAfterClose_;
    bool configure_ = false, firstRegistration_ = false, live_ = false, closing_ = false;
    bool dictationHeld_ = false, confirmationHeld_ = false, destroying_ = false;
};
} // namespace ptd
