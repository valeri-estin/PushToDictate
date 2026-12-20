#include "overlay.h"
#include <QImage>
#include <QPainter>
#include <QScopeGuard>
#include <algorithm>
#include <cmath>
#include <shellscalingapi.h>

namespace ptd::windows {
namespace {
constexpr int width = 316, height = 48;
constexpr DWORD styles = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT;
} // namespace
Overlay::Overlay(bool enabled) : enabled_(enabled) {
    // Recording already receives regular meter ticks. A static preview or
    // transcription still needs to follow monitor and work-area changes.
    reposition_.setInterval(1000);
    QObject::connect(&reposition_, &QTimer::timeout, &reposition_, [this] { present(); });
}
void Overlay::record(float peak, const QString &time) {
    if (!enabled_)
        return;
    if (state_ != State::Recording) {
        levels_.fill(0);
        reposition_.stop();
    }
    state_ = State::Recording;
    time_ = time;
    std::move(levels_.begin() + 1, levels_.end(), levels_.begin());
    levels_.back() = std::isfinite(peak) ? std::sqrt(std::clamp(peak, 0.f, 1.f)) : 0;
    present();
}
void Overlay::processing() {
    if (!enabled_)
        return;
    state_ = State::Processing;
    levels_.fill(0);
    time_.clear();
    reposition_.start();
    present();
}
void Overlay::test() {
    if (!enabled_)
        return;
    state_ = State::Test;
    time_ = "00:05";
    levels_ = {.1f, .25f, .6f, .35f, .2f, .7f, .95f, .6f, .3f, .2f, .4f, .8f, .55f, .35f, .5f, .2f, .1f};
    reposition_.start();
    present();
}
void Overlay::hide() {
    state_ = State::Hidden;
    reposition_.stop();
    levels_.fill(0);
    time_.clear();
    if (hwnd_)
        ShowWindow(hwnd_, SW_HIDE);
}
void Overlay::shutdown() {
    hide();
    if (hwnd_)
        DestroyWindow(hwnd_);
    hwnd_ = nullptr;
    enabled_ = false;
}
void Overlay::present() {
    if (state_ != State::Hidden && !draw()) {
        // Leave the main window and tray active. Never show an interactive fallback.
        shutdown();
    }
}

bool Overlay::draw() {
    const auto foreground = GetForegroundWindow();
    const auto monitor = MonitorFromWindow(foreground, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    UINT dpi = 0, vertical = 0;
    if (!monitor || !GetMonitorInfoW(monitor, &info) ||
        FAILED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi, &vertical)) || !dpi)
        return false;
    const auto &work = info.rcWork;
    const double scale = dpi / 96.0;
    SIZE size{qRound(width * scale), qRound(height * scale)};
    POINT at{work.left + (work.right - work.left - size.cx) / 2, work.top + qRound(12 * scale)};
    if (at.x < work.left || at.x + size.cx > work.right || at.y + size.cy > work.bottom)
        return false;
    if (!hwnd_)
        hwnd_ = CreateWindowExW(styles, L"STATIC", L"", WS_POPUP, at.x, at.y, size.cx, size.cy, nullptr,
                                nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd_ || (GetWindowLongPtrW(hwnd_, GWL_EXSTYLE) & styles) != styles)
        return false;

    // Qt paints directly into the premultiplied BGRA surface used by Windows.
    BITMAPINFO bitmap{};
    auto &header = bitmap.bmiHeader;
    header.biSize = sizeof(header);
    header.biWidth = size.cx;
    header.biHeight = -size.cy;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    const auto dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return false;
    auto freeDc = qScopeGuard([&] { DeleteDC(dc); });
    void *bits = nullptr;
    auto surface = CreateDIBSection(dc, &bitmap, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!surface)
        return false;
    auto freeSurface = qScopeGuard([&] { DeleteObject(surface); });
    const auto previous = SelectObject(dc, surface);
    if (!previous || previous == HGDI_ERROR || !bits)
        return false;
    auto restore = qScopeGuard([&] { SelectObject(dc, previous); });
    QImage frame(static_cast<uchar *>(bits), size.cx, size.cy, QImage::Format_ARGB32_Premultiplied);
    if (frame.isNull())
        return false;
    frame.fill(Qt::transparent);
    frame.setDevicePixelRatio(scale);
    QPainter painter(&frame);
    if (!painter.isActive())
        return false;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor("#514968"), 1));
    painter.setBrush(QColor("#24213b"));
    painter.drawRoundedRect(QRectF(.5, .5, width - 1, height - 1), 23, 23);
    QFont font("Segoe UI");
    font.setPixelSize(14);
    font.setWeight(QFont::DemiBold);
    painter.setFont(font);
    if (state_ == State::Processing) {
        const auto text = QObject::tr("Transkribiere …");
        const int start = (width - painter.fontMetrics().horizontalAdvance(text) - 27) / 2;
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor("#bba7ff"), 2.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(QRectF(start, 16, 16, 16), 30 * 16, 285 * 16);
        painter.setPen(Qt::white);
        painter.drawText(QRect(start + 27, 0, width - start - 32, height), Qt::AlignVCenter | Qt::AlignLeft,
                         text);
    } else {
        const bool preview = state_ == State::Test;
        painter.setPen(Qt::NoPen);
        painter.setBrush(preview ? QColor("#bba7ff") : QColor("#ff686e"));
        painter.drawEllipse(QPointF(22, 24), 5, 5);
        painter.setPen(Qt::white);
        painter.drawText(QRect(36, 0, 98, height), Qt::AlignLeft | Qt::AlignVCenter,
                         preview ? QObject::tr("Overlay-Test") : QObject::tr("Aufnahme"));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#c1abff"));
        for (size_t i = 0; i < levels_.size(); ++i) {
            const double bar = 3 + 23 * levels_[i];
            painter.drawRoundedRect(QRectF(138 + 5 * i, (height - bar) / 2, 3, bar), 1.5, 1.5);
        }
        painter.setPen(QColor("#534c69"));
        painter.drawLine(236, 14, 236, 34);
        painter.setPen(QColor("#f5f2ff"));
        painter.drawText(QRect(241, 0, 65, height), Qt::AlignCenter, time_);
    }
    painter.end();
    POINT source{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(hwnd_, nullptr, &at, &size, dc, &source, 0, &blend, ULW_ALPHA))
        return false;
    if (!visible() && !SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
                                    SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW))
        return false;
    return GetForegroundWindow() != hwnd_;
}
} // namespace ptd::windows
