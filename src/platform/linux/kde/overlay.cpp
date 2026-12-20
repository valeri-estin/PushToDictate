#include "overlay.h"
#include "ui/translations.h"
#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QSocketNotifier>
#include <QWindow>
#include <cmath>
#include <unistd.h>
#ifdef PTD_LAYER_SHELL
#include <LayerShellQt/Shell>
#include <LayerShellQt/Window>
#endif
namespace ptd {
namespace {
class Meter : public QWidget {
  public:
    explicit Meter(QWidget *parent) : QWidget(parent) {
        setFixedSize(72, 28);
    }
    void updateValue(double value) {
        value_ = std::clamp(value, 0.0, 1.0);
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#c3afff"));
        for (int i = 0; i < 12; ++i) {
            const double height = 3 + value_ * 24 * std::abs(std::sin(i * 0.68));
            painter.drawRoundedRect(QRectF(i * 6, 14 - height / 2, 3, height), 2, 2);
        }
    }

  private:
    double value_ = 0;
};
} // namespace
int runOverlay(int argc, char **argv) {
#ifndef PTD_LAYER_SHELL
    Q_UNUSED(argc);
    Q_UNUSED(argv);
    return 1;
#else
    LayerShellQt::Shell::useLayerShell();
    QApplication app(argc, argv);
    Translations translations(app.arguments().contains("--de"));
    if (!QGuiApplication::platformName().startsWith("wayland"))
        return 1;
    QWidget window(nullptr,
                   Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
    window.setAttribute(Qt::WA_TranslucentBackground);
    window.setAttribute(Qt::WA_ShowWithoutActivating);
    auto *layout = new QHBoxLayout(&window);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *capsule = new QFrame;
    capsule->setStyleSheet(
        "QFrame{background:#292444;border-radius:20px;} QLabel{color:white;font-size:13px;font-weight:600;}");
    auto *contents = new QHBoxLayout(capsule);
    contents->setContentsMargins(15, 6, 15, 6);
    auto *state = new QLabel(QObject::tr("● Aufnahme"));
    auto *meter = new Meter(capsule);
    auto *time = new QLabel("00:00");
    contents->addWidget(state);
    contents->addWidget(meter);
    contents->addWidget(time);
    layout->addWidget(capsule);
    window.setFixedSize(285, 42);
    window.winId();
    auto *surface = LayerShellQt::Window::get(window.windowHandle());
    if (!surface)
        return 1;
    surface->setLayer(LayerShellQt::Window::LayerOverlay);
    surface->setAnchors(LayerShellQt::Window::AnchorTop);
    surface->setMargins(QMargins(0, 12, 0, 0));
    surface->setExclusiveZone(0);
    surface->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
    surface->setScope("pushtodictate-overlay");
    QSocketNotifier input(STDIN_FILENO, QSocketNotifier::Read);
    QByteArray pending;
    QObject::connect(&input, &QSocketNotifier::activated, &window, [&] {
        char buffer[1024];
        const auto count = ::read(STDIN_FILENO, buffer, sizeof(buffer));
        if (count <= 0) {
            app.quit();
            return;
        }
        pending.append(buffer, count);
        while (pending.contains('\n')) {
            const auto end = pending.indexOf('\n');
            const auto line = pending.left(end);
            pending.remove(0, end + 1);
            const auto parts = line.split(' ');
            if (parts.first() == "hide")
                window.hide();
            else if (parts.first() == "record" && parts.size() == 3) {
                state->setText(QObject::tr("● Aufnahme"));
                meter->updateValue(parts[1].toDouble());
                time->setText(QString::fromLatin1(parts[2]));
                window.show();
            } else if (parts.first() == "processing") {
                state->setText(QObject::tr("Transkribiere …"));
                meter->updateValue(0);
                time->clear();
                window.show();
            } else if (parts.first() == "test") {
                state->setText(QObject::tr("Overlay-Test"));
                meter->updateValue(.45);
                window.show();
            }
        }
        if (pending.size() > 4096)
            pending.clear();
    });
    app.setQuitOnLastWindowClosed(false);
    return app.exec();
#endif
}
} // namespace ptd
