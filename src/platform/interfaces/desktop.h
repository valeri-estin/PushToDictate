#pragma once
#include "target.h"
#include <QFuture>
#include <QJsonObject>
#include <QObject>
#include <functional>
#include <memory>

namespace ptd {
class ITrigger : public QObject {
    Q_OBJECT
  public:
    using QObject::QObject;
    virtual bool available() const = 0;
    virtual bool bound() const = 0;
    virtual bool pending() const = 0;
    virtual QString dictationShortcut() const = 0;
    virtual QString confirmationShortcut() const = 0;
    // Local shortcut editors save synchronously before releasing the old binding.
    // Portal-managed bindings report their assignments asynchronously instead.
    using SaveShortcut = std::function<bool(const QString &)>;
    virtual void bind(const QString &stored, const SaveShortcut &save) = 0;
    virtual void restore(const QString &stored) = 0;
    virtual void close() = 0;
  signals:
    void pressed();
    void released();
    void confirmReleased();
    void lost();
    void assignmentsChanged(QString dictation, QString confirmation);
    void connectionChanged();
    void status(QString text);
};
class ISessionMonitor : public QObject {
    Q_OBJECT
  signals:
    void locked();
};
class IFocusGuard {
  public:
    virtual ~IFocusGuard() = default;
    virtual AccessibilityStatus accessibility() const = 0;
    virtual bool enableAccessibility() = 0;
    virtual bool start() = 0;
    virtual FocusSnapshot snapshot() const = 0;
    virtual bool unchanged(const FocusSnapshot &initial) const = 0;
    virtual void invalidate() = 0;
};
class ITextOutput : public QObject {
    Q_OBJECT
  public:
    using QObject::QObject;
    virtual QString id() const = 0;
    virtual bool authorized() const = 0;
    virtual void close() = 0;
  signals:
    void status(QString text);
};
// Paste authorization completes asynchronously. Direct authorization is synchronous.
class IPasteOutput : public ITextOutput {
  public:
    using ITextOutput::ITextOutput;
    virtual void authorize() = 0;
    virtual bool requestPaste() = 0;
};
class IDirectOutput : public ITextOutput {
  public:
    virtual bool authorize() = 0;
    virtual DirectTarget acquire() const = 0;
    virtual CommitResult commit(const DirectTarget &target, const QString &text) const = 0;
    virtual void cancel(const DirectTarget &target) const = 0;
};
class IClipboard {
  public:
    virtual ~IClipboard() = default;
    virtual void copy(const QString &text) = 0;
    virtual bool copyForOutput(const QString &text) = 0;
};
class IOverlay {
  public:
    virtual ~IOverlay() = default;
    virtual void record(float peak, const QString &time) = 0;
    virtual void processing() = 0;
    virtual void test() = 0;
    virtual void hide() = 0;
    virtual void shutdown() = 0;
};
class IAutostart {
  public:
    virtual ~IAutostart() = default;
    virtual bool update(bool enabled, QString &error) = 0;
    virtual bool enabled() const = 0;
};
struct Capability {
    bool supported = false;
    bool available = false;
    bool authorized = false;
};
struct PlatformCapabilities {
    Capability shortcuts, paste, direct, overlay, autostart;
    QStringList notes;
    bool minimizeToTray = false;
    bool synchronousShortcut = false;
    bool preferThemeIcon = true;
};
struct PlatformLabels {
    QString directUnavailable;
    QString shortcutLocation;
    QString shortcutInstructions;
    QString overlayHint;
    QString outputHint;
    QString grantDirect;
    QString directSetup;
    QString directReady;
    QString privacy;
    QString diagnostics;
    QString directConnected;
    QString directDisconnected;
    QString pasteGranted;
    QString protectedRecording;
    QString directDenied;
    QString directNoTarget;
    QString directProtected;
    QString directUnconfirmed;
    QString directActive;
    QString directInactive;
    QString pasteActive;
    QString pasteInactive;
};
// App paths map to opaque installation identities. A path alone never grants access.
class ITypingApps {
  public:
    virtual ~ITypingApps() = default;
    virtual QJsonObject runningApps() const = 0;
    virtual void setGrants(const QJsonObject &apps) = 0;
};
class IPlatformServices {
  public:
    virtual ~IPlatformServices() = default;
    virtual ITypingApps *typingApps() {
        return nullptr;
    }
    virtual ITrigger &trigger() = 0;
    virtual ISessionMonitor &session() = 0;
    virtual IFocusGuard &focus() = 0;
    virtual IPasteOutput &pasteOutput() = 0;
    virtual IDirectOutput &directOutput() = 0;
    virtual IClipboard &clipboard() = 0;
    virtual IOverlay &overlay() = 0;
    virtual IAutostart &autostart() = 0;
    virtual PlatformCapabilities support() const = 0;
    virtual QFuture<PlatformCapabilities> inspect() const = 0;
    virtual QString sessionName() const = 0;
    virtual const PlatformLabels &labels() const = 0;
};
} // namespace ptd
