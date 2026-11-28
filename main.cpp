#include <QApplication>
#include <QColor>
#include <QColorDialog>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDeadlineTimer>
#include <QDialog>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLineEdit>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QList>
#include <QLoggingCategory>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpressionValidator>
#include <QScopeGuard>
#include <QScreen>
#include <QStringList>
#include <QSettings>
#include <QSignalBlocker>
#include <QStyleOptionSlider>
#include <QSystemTrayIcon>
#include <QSlider>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWidget>
#include <QWindow>

#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>

#include "color_tools.h"
#include "desktop_integration.h"
#include "palette_book.h"
#include "settings_dialog.h"

namespace {
Q_LOGGING_CATEGORY(lcPickerPerformance, "colorpicker.performance", QtWarningMsg)

const auto kDefaultColor = QColor(QStringLiteral("#00AEEF"));
const QStringList kDefaultTools = {QStringLiteral("pin"), QStringLiteral("pick"),
    QStringLiteral("favorite"), QStringLiteral("shades"), QStringLiteral("settings")};

bool matchesShortcut(const QKeySequence &shortcut, const QKeyEvent *event)
{
    if (shortcut.isEmpty()) return false;
    const auto expected = shortcut[0];
    return event->keyCombination() == expected ||
        (expected.key() == Qt::Key_Return && event->key() == Qt::Key_Enter &&
         expected.keyboardModifiers() == (event->modifiers() & ~Qt::KeypadModifier));
}

class ToolButton final : public QPushButton {
public:
    ToolButton(const QString &symbol, const QString &tip, QWidget *parent = nullptr)
        : QPushButton(parent), m_symbol(symbol)
    {
        setToolTip(tip);
        setAccessibleName(tip);
        setFixedSize(28, 27);
        setCursor(Qt::PointingHandCursor);
        setStyleSheet(QStringLiteral("QPushButton{background:transparent;border:0;border-radius:6px}"
                                     "QPushButton:hover,QPushButton:focus{background:rgba(0,0,0,30)}"
                                     "QPushButton:checked{background:rgba(0,0,0,48)}"));
    }

    void setColors(const QColor &foreground, const QColor &surface)
    {
        m_iconColor = foreground;
        m_surfaceColor = surface;
        update();
    }

    QIcon glyph(const QColor &foreground, const QColor &surface) const
    {
        QPixmap pixmap(40, 40);
        pixmap.setDevicePixelRatio(2);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(10, 10);
        painter.scale(.75, .75);
        drawGlyph(painter, foreground, surface);
        painter.end();
        return QIcon(pixmap);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPushButton::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(width() / 2.0, height() / 2.0);
        painter.scale(.7, .7);
        drawGlyph(painter, m_iconColor, m_surfaceColor);
    }

private:
    void drawGlyph(QPainter &p, const QColor &foreground, const QColor &surface) const
    {
        p.setPen(QPen(foreground, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        const QPointF c(0, 0);
        if (m_symbol == QStringLiteral("pin")) {
            p.setPen(Qt::NoPen); p.setBrush(foreground);
            p.drawEllipse(QPointF(c.x(), c.y() - 5), 6, 6);
            p.setPen(QPen(foreground, 2.5, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(c.x(), c.y()), QPointF(c.x(), c.y() + 9));
        } else if (m_symbol == QStringLiteral("pick")) {
            p.drawLine(QPointF(c.x() + 7, c.y() - 8), QPointF(c.x() - 6, c.y() + 5));
            p.drawLine(QPointF(c.x() - 6, c.y() + 5), QPointF(c.x() - 8, c.y() + 10));
            p.drawLine(QPointF(c.x() - 8, c.y() + 10), QPointF(c.x() - 3, c.y() + 8));
            p.drawLine(QPointF(c.x() + 5, c.y() - 10), QPointF(c.x() + 9, c.y() - 6));
        } else if (m_symbol == QStringLiteral("favorite")) {
            p.drawRoundedRect(QRectF(c.x() - 9, c.y() - 10, 18, 20), 4, 4);
            p.drawLine(QPointF(c.x() - 4, c.y() - 4), QPointF(c.x() + 4, c.y() - 4));
            p.drawLine(QPointF(c.x() - 4, c.y()), QPointF(c.x() + 4, c.y()));
            p.drawLine(QPointF(c.x() - 4, c.y() + 4), QPointF(c.x() + 2, c.y() + 4));
        } else if (m_symbol == QStringLiteral("shades")) {
            QPainterPath drop;
            drop.moveTo(0, -11);
            drop.cubicTo(2, -6, 7, -2, 7, 3);
            drop.cubicTo(7, 12, -7, 12, -7, 3);
            drop.cubicTo(-7, -2, -2, -6, 0, -11);
            p.drawPath(drop);
            p.drawLine(QPointF(-5, 3), QPointF(5, 3));
        } else if (m_symbol == QStringLiteral("focus")) {
            p.drawEllipse(c, 10, 10);
            p.setPen(Qt::NoPen);
            p.setBrush(foreground);
            p.drawPie(QRectF(-10, -10, 20, 20), 90 * 16, 180 * 16);
        } else if (m_symbol == QStringLiteral("paste") || m_symbol == QStringLiteral("copy")) {
            p.drawRoundedRect(QRectF(-5, -10, 13, 15), 2, 2);
            p.drawPolyline(QPolygonF({QPointF(-9, -4), QPointF(-9, 9), QPointF(3, 9)}));
        } else if (m_symbol == QStringLiteral("random")) {
            p.drawRoundedRect(QRectF(-9, -9, 18, 18), 3, 3);
            p.setBrush(foreground);
            for (const QPointF dot : {QPointF(-4, -4), c, QPointF(4, 4)}) p.drawEllipse(dot, .8, .8);
        } else if (m_symbol == QStringLiteral("settings")) {
            p.setBrush(foreground); p.drawEllipse(c, 8, 8);
            p.setBrush(surface); p.drawEllipse(c, 3, 3);
            p.setBrush(Qt::NoBrush);
            for (int i = 0; i < 8; ++i) {
                const qreal a = 3.141592653589793 * i / 4.0;
                p.drawLine(QPointF(c.x() + std::cos(a) * 9, c.y() + std::sin(a) * 9),
                           QPointF(c.x() + std::cos(a) * 11, c.y() + std::sin(a) * 11));
            }
        }
    }

    QString m_symbol;
    QColor m_iconColor = QColor("#f4f4f4");
    QColor m_surfaceColor = kDefaultColor;
};

struct CapturedScreen {
    QRect geometry;
    QImage image;
};

struct PickStartupTiming {
    QElapsedTimer timer;
    int delay = 0;
    qint64 captureStarted = 0;
    qint64 captureFinished = 0;
};

class ScreenPickOverlay final : public QWidget {
public:
    ScreenPickOverlay(const QList<CapturedScreen> &screens,
                      std::function<void(QColor)> finished, QWidget *parent,
                      QKeySequence confirm = QKeySequence(Qt::Key_Return), QKeySequence cancel = QKeySequence(Qt::Key_Escape))
        : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
          m_screens(screens), m_finished(std::move(finished)), m_pointer(QCursor::pos()),
          m_confirm(std::move(confirm)), m_cancel(std::move(cancel))
    {
        QRect desktop;
        for (const auto &screen : m_screens) desktop = desktop.united(screen.geometry);
        setGeometry(desktop);
        setAttribute(Qt::WA_OpaquePaintEvent);
        setCursor(Qt::CrossCursor);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setWindowTitle(QStringLiteral("屏幕拾色"));
        m_sample = sampleAt(m_pointer);
    }

    void setLivePreview(const QRect &globalRect, std::function<QPixmap(QColor)> render)
    {
        m_previewRect = globalRect.translated(-geometry().topLeft());
        m_renderPreview = std::move(render);
        updatePreview();
    }

    void trackStartup(const PickStartupTiming &timing)
    {
        m_startup = timing;
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        const auto reportStartup = qScopeGuard([this] {
            if (!m_startup.timer.isValid()) return;
            qCDebug(lcPickerPerformance).nospace()
                << "picker_startup delay_ms=" << m_startup.delay << " wait_ms=" << m_startup.captureStarted
                << " capture_ms=" << m_startup.captureFinished - m_startup.captureStarted
                << " first_paint_ms=" << m_startup.timer.elapsed() << " screens=" << m_screens.size();
            m_startup.timer.invalidate();
        });
        QPainter painter(this);
        const QRegion &dirty = event->region();
        painter.fillRect(event->rect(), Qt::black);
        for (const auto &screen : m_screens) {
            const QRect target = screen.geometry.translated(-geometry().topLeft());
            if (dirty.intersects(target)) painter.drawImage(target, screen.image);
        }

        const QPoint pointer = mapFromGlobal(m_pointer);
        if (m_previewVisible && !m_preview.isNull() && dirty.intersects(m_previewRect))
            painter.drawPixmap(m_previewRect, m_preview);

        const auto [screen, pixel, color] = m_sample;
        if (!screen || !dirty.intersects(lensArea(m_pointer))) return;
        const QRect lens(pointer.x() - 41, pointer.y() - 41, 82, 82);
        QPainterPath clip;
        clip.addEllipse(lens);
        painter.save();
        painter.setClipPath(clip);
        painter.fillRect(lens, color);
        painter.drawImage(QRectF(lens.adjusted(5, 5, -5, -5)), screen->image,
                          QRectF(pixel.x() - 4, pixel.y() - 4, 9, 9));
        painter.setPen(Qt::black);
        painter.drawRect(QRect(pointer - QPoint(5, 5), QSize(9, 9)));
        painter.setPen(Qt::white);
        painter.drawRect(QRect(pointer - QPoint(4, 4), QSize(7, 7)));
        painter.restore();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(color, 5));
        painter.drawEllipse(lens.adjusted(2, 2, -2, -2));
        painter.setPen(QPen(QColor(255, 255, 255, 210), 1));
        painter.drawEllipse(lens);

        const QRect screenRect = screen->geometry.translated(-geometry().topLeft());
        const int labelX = qBound(screenRect.left(), pointer.x() - 40, qMax(screenRect.left(), screenRect.right() - 80));
        const int labelY = pointer.y() + 70 < screenRect.bottom() ? pointer.y() + 48 : pointer.y() - 69;
        const QRect label(labelX, labelY, 80, 21);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(26, 26, 26, 235));
        painter.drawRoundedRect(label, 5, 5);
        painter.setPen(Qt::white);
        painter.drawText(label, Qt::AlignCenter, hexCode(color));
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        const QPoint pointer = event->globalPosition().toPoint();
        if (pointer == m_pointer) return;
        update(lensArea(m_pointer));
        m_pointer = pointer;
        m_sample = sampleAt(pointer);
        update(lensArea(pointer));
        updatePreview();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::RightButton) { finish(QColor()); return; }
        if (event->button() == Qt::LeftButton) choose(event->globalPosition().toPoint());
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (matchesShortcut(m_cancel, event)) finish(QColor());
        else if (matchesShortcut(m_confirm, event)) choose(m_pointer);
        else QWidget::keyPressEvent(event);
    }

    void closeEvent(QCloseEvent *event) override
    {
        finish(QColor());
        event->accept();
    }

private:
    struct ScreenSample {
        const CapturedScreen *screen = nullptr;
        QPoint pixel;
        QColor color;
    };

    QRect lensArea(const QPoint &global) const
    {
        return QRect(mapFromGlobal(global) - QPoint(84, 75), QSize(169, 151));
    }

    ScreenSample sampleAt(const QPoint &pos) const
    {
        for (const auto &screen : m_screens) {
            if (!screen.geometry.contains(pos) || screen.image.isNull()) continue;
            const QPoint local = pos - screen.geometry.topLeft();
            const QPoint pixel(int(qint64(local.x()) * screen.image.width() / screen.geometry.width()),
                               int(qint64(local.y()) * screen.image.height() / screen.geometry.height()));
            return {&screen, pixel, screen.image.pixelColor(pixel)};
        }
        return {};
    }

    void updatePreview()
    {
        if (!m_renderPreview) return;
        const bool visible = !m_previewRect.adjusted(-12, -12, 12, 12).contains(mapFromGlobal(m_pointer));
        if (visible != m_previewVisible) {
            m_previewVisible = visible;
            if (!m_preview.isNull()) update(m_previewRect);
        }
        if (!visible || !m_sample.screen || m_sample.color == m_previewColor) return;
        const qint64 remaining = m_previewTimer.isValid() ? 25 - m_previewTimer.elapsed() : 0;
        if (remaining > 0) {
            if (!m_previewPending) {
                m_previewPending = true;
                QTimer::singleShot(remaining, Qt::PreciseTimer, this, [this] {
                    m_previewPending = false;
                    if (!m_done) updatePreview();
                });
            }
            return;
        }
        m_previewTimer.start();
        m_previewColor = m_sample.color;
        m_preview = m_renderPreview(m_previewColor);
        update(m_previewRect);
    }

    void choose(const QPoint &pos)
    {
        if (const auto sample = sampleAt(pos); sample.screen) finish(sample.color);
    }

    void finish(const QColor &color)
    {
        if (m_done) return;
        m_done = true;
        hide();
        m_finished(color);
        deleteLater();
    }

    const QList<CapturedScreen> m_screens;
    std::function<void(QColor)> m_finished;
    QPoint m_pointer;
    ScreenSample m_sample;
    QKeySequence m_confirm;
    QKeySequence m_cancel;
    QRect m_previewRect;
    std::function<QPixmap(QColor)> m_renderPreview;
    QPixmap m_preview;
    QColor m_previewColor;
    QElapsedTimer m_previewTimer;
    PickStartupTiming m_startup;
    bool m_previewVisible = false;
    bool m_previewPending = false;
    bool m_done = false;
};

class ChannelSlider final : public QSlider {
public:
    explicit ChannelSlider(QWidget *parent) : QSlider(Qt::Horizontal, parent) {}

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        const auto handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const int x = qRound(event->position().x());
        if (event->button() == Qt::LeftButton && !handle.contains(event->position().toPoint())) {
            setValue(QStyle::sliderValueFromPosition(minimum(), maximum(), x - handle.width() / 2,
                                                    width() - handle.width(), option.upsideDown));
        }
        QSlider::mousePressEvent(event);
    }
};

class ShadeButton final : public QPushButton {
public:
    explicit ShadeButton(QWidget *parent) : QPushButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setColor(const QColor &color, const QString &rowName)
    {
        m_color = color;
        const auto name = rowName + QLatin1Char(' ') + hexCode(color);
        setToolTip(name);
        setAccessibleName(name);
        update();
    }

    QColor color() const { return m_color; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), m_color);
        if (underMouse() || hasFocus()) {
            painter.setPen(QPen(darkColor(m_color) ? Qt::white : Qt::black, 1));
            painter.drawRect(rect().adjusted(1, 1, -2, -2));
        }
    }

private:
    QColor m_color;
};

class PickerWindow final : public QWidget {
public:
    explicit PickerWindow(QSettings::Format format = QSettings::NativeFormat, DesktopIntegration *desktop = nullptr)
        : m_settings(format, QSettings::UserScope, QStringLiteral("ColorPicker"), QStringLiteral("DesktopPicker")),
          m_palettes(PaletteBook::load(m_settings)), m_desktop(desktop)
    {
        m_color = parseHex(m_settings.value(QStringLiteral("lastColor")).toString());
        if (!m_color.isValid()) m_color = kDefaultColor;
        m_selectedPalette = qBound(0, m_settings.value(QStringLiteral("selectedPalette")).toInt(), int(m_palettes.size()) - 1);
        readPreferences();

        setWindowTitle(QStringLiteral("拾色器"));
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        setWindowIcon(QIcon(QStringLiteral(":/icons/color-picker.png")));
        setMinimumSize(440, 150);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        resize(440, 150);

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        createToolbar(root);
        createActions();
        for (const auto &item : m_tools)
            if (!m_toolOrder.contains(item.id)) m_toolOrder.append(item.id);
        rebuildToolbar();
        createShades(root);
        root->addStretch(1);
        createColorEditor(root);
        createTray();
        syncEditors();
        updateAppearance();
        restoreGeometry(m_settings.value(QStringLiteral("windowGeometry")).toByteArray());
        setFocus(Qt::OtherFocusReason);
        if (m_desktop) initializeShortcuts();
    }

    ~PickerWindow() override
    {
        if (m_desktop) {
            m_desktop->clearShortcuts();
            m_desktop->setActivationHandler({});
            m_desktop->setShortcutHandler({});
        }
        if (m_book) delete m_book.data();
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        m_settings.setValue(QStringLiteral("windowGeometry"), saveGeometry());
        if (m_book) m_book->close();
        if (m_tray && m_tray->isVisible()) {
            hide();
            event->ignore();
            return;
        }
        QWidget::closeEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), m_color);
        if (!m_focusAction->isChecked()) {
            painter.setPen(darkColor(m_color) ? QColor(255, 255, 255, 35) : QColor(0, 0, 0, 35));
            painter.drawLine(0, 32, width(), 32);
        }
    }

    void contextMenuEvent(QContextMenuEvent *event) override
    {
        m_menu->exec(event->globalPos());
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        auto *field = qobject_cast<QLineEdit *>(watched);
        if (!field) return QWidget::eventFilter(watched, event);
        if (event->type() == QEvent::FocusOut) commitField(field);
        if (event->type() == QEvent::KeyPress) {
            const auto *key = static_cast<QKeyEvent *>(event);
            const bool brighter = matchesShortcut(m_localKeys.value(QStringLiteral("brighten")), key);
            if (brighter || matchesShortcut(m_localKeys.value(QStringLiteral("darken")), key)) {
                stepColor(brighter ? 1 : -1);
                return true;
            }
        }
        if (event->type() == QEvent::Wheel && field->hasFocus()) {
            const int delta = static_cast<QWheelEvent *>(event)->angleDelta().y();
            if (delta != 0) stepColor(delta > 0 ? 1 : -1);
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (m_focusAction->isChecked() && matchesShortcut(m_localKeys.value(QStringLiteral("focusExit")), event)) {
            m_focusAction->setChecked(false);
            return;
        }
        QWidget::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            const auto edges = resizeEdges(event->position().toPoint());
            if (edges && windowHandle()->startSystemResize(edges)) return;
            if (event->position().y() < 33) {
                if (!windowHandle()->startSystemMove()) {
                    m_dragging = true;
                    m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
                }
                return;
            }
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (m_dragging && event->buttons().testFlag(Qt::LeftButton)) {
            move(event->globalPosition().toPoint() - m_dragOffset);
            return;
        }
        const auto edges = resizeEdges(event->position().toPoint());
        if (edges == (Qt::LeftEdge | Qt::TopEdge) || edges == (Qt::RightEdge | Qt::BottomEdge))
            setCursor(Qt::SizeFDiagCursor);
        else if (edges == (Qt::RightEdge | Qt::TopEdge) || edges == (Qt::LeftEdge | Qt::BottomEdge))
            setCursor(Qt::SizeBDiagCursor);
        else if (edges & (Qt::LeftEdge | Qt::RightEdge)) setCursor(Qt::SizeHorCursor);
        else if (edges) setCursor(Qt::SizeVerCursor);
        else unsetCursor();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        m_dragging = false;
        QWidget::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && event->position().y() < 33) toggleMaximized();
        else QWidget::mouseDoubleClickEvent(event);
    }

    void changeEvent(QEvent *event) override
    {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::WindowStateChange && m_maximize)
            m_maximize->setText(isMaximized() ? QStringLiteral("❐") : QStringLiteral("□"));
    }

private:
    struct Tool {
        QString id;
        QAction *action;
        ToolButton *button;
    };

    struct LocalCommand {
        QString id;
        QString label;
        QKeySequence defaultKey;
        QAction *action;
        bool pickerOnly;
    };

    struct PendingPaste {
        DesktopIntegration::WindowId target;
        int key;
        QString text;
        QDeadlineTimer deadline;
    };

    void initializeShortcuts()
    {
        m_pasteTimer.setInterval(25);
        connect(&m_pasteTimer, &QTimer::timeout, this, &PickerWindow::finishShortcutPaste);
        m_desktop->setActivationHandler([this] { QTimer::singleShot(0, this, [this] { restoreWindow(); }); });
        m_desktop->setShortcutHandler([this](int slot, DesktopIntegration::Operation operation, int key) {
            const auto target = DesktopIntegration::foregroundWindow();
            QTimer::singleShot(0, this, [this, slot, operation, key, target] {
                if (m_picking || QApplication::activeModalWidget()) return;
                if (operation == DesktopIntegration::Operation::Pick) captureShortcutColor(slot);
                else beginShortcutPaste(slot, key, target);
            });
        });
        restoreShortcuts();
    }

    void restoreShortcuts()
    {
        m_shortcutStatus = m_desktop->registerShortcuts(m_shortcuts, true).join(QLatin1Char('\n'));
    }

    void shortcutFeedback(const QString &message)
    {
        if (isActiveWindow()) feedback(message);
        else if (m_tray) m_tray->showMessage(windowTitle(), message, QSystemTrayIcon::NoIcon, 1400);
    }

    void captureShortcutColor(int slot)
    {
        const QColor color = DesktopIntegration::sampleCursor();
        if (!color.isValid()) {
            shortcutFeedback(QStringLiteral("无法读取光标下的颜色。"));
            return;
        }
        m_slotColors[slot] = color;
        const auto code = hexCode(color);
        m_settings.setValue(QStringLiteral("colorSlots/%1").arg(slot + 1), code);
        setColor(color);
        shortcutFeedback(QStringLiteral("颜色槽 %1 已保存 %2").arg(slot + 1).arg(code));
    }

    void beginShortcutPaste(int slot, int key, DesktopIntegration::WindowId target)
    {
        if (!m_slotColors[slot].isValid()) {
            shortcutFeedback(QStringLiteral("颜色槽 %1 尚未取色。").arg(slot + 1));
            return;
        }
        m_pendingPaste = PendingPaste{target, key, hexCode(m_slotColors[slot]), QDeadlineTimer(2000)};
        m_pasteTimer.start();
        finishShortcutPaste();
    }

    void finishShortcutPaste()
    {
        if (!m_pendingPaste) return;
        const bool foregroundMatches = m_pendingPaste->target &&
            DesktopIntegration::foregroundWindow() == m_pendingPaste->target;
        const bool keysDown = DesktopIntegration::shortcutKeysDown(m_pendingPaste->key);
        if (foregroundMatches && keysDown && !m_pendingPaste->deadline.hasExpired()) return;

        m_pasteTimer.stop();
        const auto paste = std::move(*m_pendingPaste);
        m_pendingPaste.reset();
        QApplication::clipboard()->setText(paste.text);
        if (!foregroundMatches || keysDown || !DesktopIntegration::sendPaste(paste.target))
            shortcutFeedback(QStringLiteral("已复制 %1，可手动按 Ctrl+V 粘贴。").arg(paste.text));
    }

    void readPreferences()
    {
        m_captionLeft = m_settings.value(QStringLiteral("captionLeft"), false).toBool();
        m_captionStyle = qBound(0, m_settings.value(QStringLiteral("captionStyle"), 0).toInt(), 2);
        m_colorfulCaption = m_settings.value(QStringLiteral("colorfulCaption"), false).toBool();
        m_realTime = m_settings.value(QStringLiteral("pickerRealTime"), true).toBool();
        m_visibleTools = m_settings.value(QStringLiteral("toolbar"), kDefaultTools).toStringList();
        m_toolOrder = m_settings.value(QStringLiteral("toolOrder"), m_visibleTools).toStringList();
        m_toolOrder.removeDuplicates();
        for (int slot = 0; slot < kColorSlotCount; ++slot) {
            auto &shortcuts = m_shortcuts.colors[slot];
            shortcuts.pick = readShortcut(QStringLiteral("globalShortcuts/pick%1").arg(slot + 1), shortcuts.pick);
            shortcuts.paste = readShortcut(QStringLiteral("globalShortcuts/paste%1").arg(slot + 1), shortcuts.paste);
            m_slotColors[slot] = parseHex(m_settings.value(QStringLiteral("colorSlots/%1").arg(slot + 1)).toString());
        }
        m_shortcuts.show = readShortcut(QStringLiteral("globalShortcuts/show"), m_shortcuts.show);
    }

    QKeySequence readShortcut(const QString &setting, const QKeySequence &fallback) const
    {
        return QKeySequence::fromString(m_settings.value(setting, fallback.toString(QKeySequence::PortableText)).toString(),
                                        QKeySequence::PortableText);
    }

    void addLocalShortcut(const QString &id, const QString &label, const QString &shortcut,
                          QAction *action = nullptr, bool pickerOnly = false)
    {
        const auto defaultKey = QKeySequence::fromString(shortcut, QKeySequence::PortableText);
        const auto key = readShortcut(QStringLiteral("localShortcuts/") + id, defaultKey);
        m_localCommands.append({id, label, defaultKey, action, pickerOnly});
        m_localKeys.insert(id, key);
        if (action) action->setShortcut(key);
    }

    QAction *action(const QString &id, const QString &label, const QString &shortcut, std::function<void()> run = {})
    {
        auto *item = new QAction(label, this);
        addLocalShortcut(id, label, shortcut, item);
        addAction(item);
        if (run) connect(item, &QAction::triggered, this, std::move(run));
        return item;
    }

    void tool(const QString &id, QAction *action, const QString &tip = {})
    {
        auto *button = new ToolButton(id, tip.isEmpty() ? action->text() : tip, m_header);
        button->setObjectName(id + QStringLiteral("Tool"));
        button->setCheckable(action->isCheckable());
        connect(button, &QPushButton::clicked, action, &QAction::trigger);
        connect(action, &QAction::toggled, button, &QPushButton::setChecked);
        m_tools.append({id, action, button});
    }

    void createActions()
    {
        m_pinAction = action(QStringLiteral("pin"), QStringLiteral("置顶窗口"), QStringLiteral("Ctrl+F"));
        m_pinAction->setCheckable(true);
        connect(m_pinAction, &QAction::toggled, this, [this](bool checked) {
            const auto state = windowState();
            setWindowFlag(Qt::WindowStaysOnTopHint, checked);
            setWindowState(state);
            show();
        });
        auto *pick = action(QStringLiteral("pick"), QStringLiteral("开始拾色"), QStringLiteral("Ctrl+P"), [this] { beginPick(); });
        auto *book = action(QStringLiteral("book"), QStringLiteral("颜色收藏本"), QStringLiteral("Ctrl+Shift+B"), [this] { showFavorites(); });
        auto *save = action(QStringLiteral("save"), QStringLiteral("收藏当前色"), QStringLiteral("Ctrl+S"), [this] { saveCurrentColor(); });
        m_shadeAction = action(QStringLiteral("shades"), QStringLiteral("色阶"), QStringLiteral("Ctrl+T"));
        m_shadeAction->setCheckable(true);
        connect(m_shadeAction, &QAction::toggled, this, [this] { updateEditorVisibility(); });
        m_focusAction = action(QStringLiteral("focus"), QStringLiteral("专注模式"), QStringLiteral("Ctrl+Shift+F"));
        m_focusAction->setCheckable(true);
        connect(m_focusAction, &QAction::toggled, this, [this](bool on) {
            m_focusButton->setVisible(on || m_visibleTools.contains(QStringLiteral("focus")));
            updateEditorVisibility();
            updateToolbarColors();
            if (on) m_focusButton->setFocus(Qt::OtherFocusReason);
        });

        auto *random = action(QStringLiteral("random"), QStringLiteral("随机颜色"), QStringLiteral("Ctrl+M"), [this] {
            setColor(QColor::fromRgb(QRandomGenerator::global()->generate() & 0xFFFFFF));
        });
        auto *invert = action(QStringLiteral("invert"), QStringLiteral("反色"), QStringLiteral("Ctrl+N"), [this] {
            setColor(QColor(255 - m_color.red(), 255 - m_color.green(), 255 - m_color.blue()));
        });
        auto *paste = action(QStringLiteral("readClipboard"), QStringLiteral("读取剪贴板颜色"), QStringLiteral("Ctrl+Shift+V"), [this] {
            const QColor color = clipboardColor(QApplication::clipboard()->text());
            if (color.isValid()) setColor(color);
            else feedback(QStringLiteral("剪贴板中没有可用的 HEX 或 RGB 色值"));
        });
        auto *copyHexAction = action(QStringLiteral("copyHex"), QStringLiteral("复制 HEX 色值"), QStringLiteral("Ctrl+W"), [this] {
            copyColor(hexCode(m_color));
        });
        auto *copyRgbAction = action(QStringLiteral("copyRgb"), QStringLiteral("复制 RGB 色值"), QStringLiteral("Ctrl+Shift+W"), [this] {
            copyColor(rgbCode(m_color));
        });
        auto *choose = action(QStringLiteral("palette"), QStringLiteral("从调色盘选择…"), {}, [this] {
            const auto color = QColorDialog::getColor(m_color, this, QStringLiteral("选择颜色"));
            if (color.isValid()) setColor(color);
        });
        auto *settings = action(QStringLiteral("settings"), QStringLiteral("设置"), QStringLiteral("Ctrl+,"), [this] { showSettings(); });
        auto *exit = action(QStringLiteral("quit"), QStringLiteral("退出拾色器"), QStringLiteral("Ctrl+Q"), [] { QCoreApplication::quit(); });

        addLocalShortcut(QStringLiteral("pickConfirm"), QStringLiteral("拾色时确认"), QStringLiteral("Return"), nullptr, true);
        addLocalShortcut(QStringLiteral("pickCancel"), QStringLiteral("拾色时取消"), QStringLiteral("Esc"), nullptr, true);
        addLocalShortcut(QStringLiteral("focusExit"), QStringLiteral("退出专注模式"), QStringLiteral("Esc"));
        addLocalShortcut(QStringLiteral("brighten"), QStringLiteral("色值输入时微调加一"), QStringLiteral("Up"));
        addLocalShortcut(QStringLiteral("darken"), QStringLiteral("色值输入时微调减一"), QStringLiteral("Down"));

        tool(QStringLiteral("pin"), m_pinAction);
        tool(QStringLiteral("pick"), pick);
        tool(QStringLiteral("favorite"), book);
        tool(QStringLiteral("shades"), m_shadeAction);
        tool(QStringLiteral("settings"), settings);
        tool(QStringLiteral("focus"), m_focusAction, QStringLiteral("切换专注模式"));
        m_focusButton = m_tools.last().button;
        tool(QStringLiteral("paste"), paste);
        tool(QStringLiteral("random"), random);

        m_menu = new QMenu(this);
        m_menu->addActions({m_pinAction, pick, book, save});
        m_menu->addSeparator();
        m_menu->addActions({copyHexAction, copyRgbAction, paste, choose});
        m_menu->addSeparator();
        m_menu->addActions({m_shadeAction, m_focusAction, random, invert});
        m_menu->addSeparator();
        m_menu->addActions({settings, exit});
    }

    void createToolbar(QVBoxLayout *root)
    {
        m_header = new QWidget(this);
        m_header->setFixedHeight(33);
        m_header->setMouseTracking(true);
        m_headerLayout = new QHBoxLayout(m_header);
        m_headerLayout->setContentsMargins(8, 0, 5, 1);
        m_headerLayout->setSpacing(1);

        m_minimize = captionButton(QStringLiteral("−"), QStringLiteral("最小化"));
        m_maximize = captionButton(QStringLiteral("□"), QStringLiteral("最大化 / 还原"));
        m_close = captionButton(QStringLiteral("×"), QStringLiteral("关闭"));
        connect(m_minimize, &QPushButton::clicked, this, &QWidget::showMinimized);
        connect(m_maximize, &QPushButton::clicked, this, &PickerWindow::toggleMaximized);
        connect(m_close, &QPushButton::clicked, this, &QWidget::close);
        root->addWidget(m_header);
    }

    QPushButton *captionButton(const QString &text, const QString &name)
    {
        auto *button = new QPushButton(text, m_header);
        button->setFixedSize(29, 26);
        button->setToolTip(name);
        button->setObjectName(QStringLiteral("windowCaption"));
        button->setAccessibleName(name);
        button->setCursor(Qt::PointingHandCursor);
        return button;
    }

    void rebuildToolbar()
    {
        while (auto *item = m_headerLayout->takeAt(0)) delete item;
        const auto addCaptions = [this] {
            const QList<QPushButton *> buttons = m_captionLeft
                ? QList<QPushButton *>{m_close, m_minimize, m_maximize}
                : QList<QPushButton *>{m_minimize, m_maximize, m_close};
            for (auto *button : buttons) m_headerLayout->addWidget(button);
        };
        if (m_captionLeft) addCaptions();
        for (const auto &id : m_toolOrder) {
            for (const auto &item : m_tools) {
                if (item.id != id) continue;
                m_headerLayout->addWidget(item.button);
                item.button->setVisible(m_visibleTools.contains(id) ||
                                        (item.action == m_focusAction && m_focusAction->isChecked()));
                break;
            }
        }
        m_headerLayout->addStretch();
        if (!m_captionLeft) addCaptions();
        m_headerLayout->activate();
    }

    void createColorEditor(QVBoxLayout *root)
    {
        m_editor = new QWidget(this);
        m_editor->setObjectName(QStringLiteral("colorEditor"));
        auto *rows = new QVBoxLayout(m_editor);
        rows->setContentsMargins(10, 1, 10, 8);
        rows->setSpacing(6);
        const std::array<QString, 3> names{QStringLiteral("红色"), QStringLiteral("绿色"), QStringLiteral("蓝色")};
        for (int i = 0; i < 3; ++i) {
            auto *row = new QHBoxLayout;
            row->setSpacing(10);
            auto *slider = new ChannelSlider(m_editor);
            slider->setRange(0, 255);
            slider->setFixedHeight(25);
            slider->setAccessibleName(names[i]);
            m_sliders[i] = slider;
            auto *field = valueField(names[i], 44);
            field->setObjectName(QStringLiteral("channel%1").arg(i));
            field->setMaxLength(3);
            field->setValidator(new QIntValidator(0, 255, field));
            m_values[i] = field;
            connect(slider, &QSlider::valueChanged, this, [this, i](int value) { setChannel(i, value); });
            connect(field, &QLineEdit::textEdited, this, [this, field, i](const QString &text) {
                if (field->hasAcceptableInput()) setChannel(i, text.toInt(), field);
            });
            row->addWidget(slider, 1);
            row->addWidget(field);
            if (i == 2) {
                m_hex = valueField(QStringLiteral("HEX 色值"), 91);
                m_hex->setObjectName(QStringLiteral("hexValue"));
                m_hex->setMaxLength(7);
                m_hex->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("#?[a-fA-F0-9]{1,6}")), m_hex));
                connect(m_hex, &QLineEdit::textEdited, this, [this](const QString &text) {
                    if (text.size() == (text.startsWith(QLatin1Char('#')) ? 7 : 6)) setColor(parseHex(text), m_hex);
                });
                row->addWidget(m_hex);
                m_copyHex = new ToolButton(QStringLiteral("copy"), QStringLiteral("复制 HEX 色值"), m_editor);
                m_copyHex->setObjectName(QStringLiteral("copyHex"));
                m_copyHex->setFixedSize(25, 25);
                connect(m_copyHex, &QPushButton::clicked, this, [this] { copyColor(hexCode(m_color)); });
                row->addWidget(m_copyHex);
            } else {
                row->addSpacing(136);
            }
            rows->addLayout(row);
        }
        root->addWidget(m_editor);
    }

    QLineEdit *valueField(const QString &label, int width)
    {
        auto *field = new QLineEdit(m_editor);
        field->setFixedSize(width, 25);
        field->setAlignment(Qt::AlignCenter);
        field->setAccessibleName(label);
        field->setToolTip(label);
        field->installEventFilter(this);
        connect(field, &QLineEdit::returnPressed, this, [this, field] { commitField(field); });
        return field;
    }

    void commitField(QLineEdit *field)
    {
        if (field == m_hex) setColor(parseHex(field->text()));
        else syncEditors();
    }

    void setChannel(int channel, int value, QLineEdit *source = nullptr)
    {
        auto color = m_color;
        if (channel == 0) color.setRed(value);
        else if (channel == 1) color.setGreen(value);
        else color.setBlue(value);
        setColor(color, source);
    }

    void stepColor(int delta)
    {
        const auto step = [delta](int value) { return qBound(0, value + delta, 255); };
        setColor(QColor(step(m_color.red()), step(m_color.green()), step(m_color.blue())));
    }

    void setColor(const QColor &color, QLineEdit *source = nullptr, bool persist = true)
    {
        const bool changed = color.isValid() && color != m_color;
        if (changed) m_color = color;
        syncEditors(source);
        if (!changed) return;
        if (persist) {
            m_settings.setValue(QStringLiteral("lastColor"), hexCode(m_color));
            updateTrayTooltip();
        }
        updateAppearance();
        updateShades();
    }

    void syncEditors(QLineEdit *source = nullptr)
    {
        const std::array<int, 3> rgb{m_color.red(), m_color.green(), m_color.blue()};
        for (int i = 0; i < 3; ++i) {
            const QSignalBlocker blocker(m_sliders[i]);
            m_sliders[i]->setValue(rgb[i]);
            const auto value = QString::number(rgb[i]);
            if (m_values[i] != source && m_values[i]->text() != value) m_values[i]->setText(value);
        }
        const auto hex = hexCode(m_color);
        if (m_hex != source && m_hex->text() != hex) m_hex->setText(hex);
    }

    void updateAppearance()
    {
        const bool dark = darkColor(m_color);
        if (!m_editorStyled || m_darkEditor != dark) {
            m_editorStyled = true;
            m_darkEditor = dark;
            const auto foreground = dark ? QStringLiteral("#f7f7f7") : QStringLiteral("#171717");
            const auto base = dark ? QStringLiteral("rgba(255,255,255,42)") : QStringLiteral("rgba(0,0,0,28)");
            m_editor->setStyleSheet(QStringLiteral(
                "QLineEdit{background:%1;color:%2;border:1px solid transparent;border-radius:4px;"
                "font-family:'Segoe UI';font-size:15px;font-weight:600;}"
                "QLineEdit:focus{border:1px solid %2;}").arg(base, foreground));
            const std::array<QString, 3> tracks{QStringLiteral("#ff5739"), QStringLiteral("#69c33b"), QStringLiteral("#41a5e1")};
            const auto groove = dark ? QStringLiteral("rgba(255,255,255,115)") : QStringLiteral("rgba(23,23,23,88)");
            for (int i = 0; i < 3; ++i) {
                m_sliders[i]->setStyleSheet(QStringLiteral(
                    "QSlider::groove:horizontal{height:10px;background:%1;border-radius:5px;}"
                    "QSlider::sub-page:horizontal{background:%2;border-radius:5px;}"
                    "QSlider::add-page:horizontal{background:transparent;}"
                    "QSlider::handle:horizontal{width:21px;margin:-5px 0;background:white;border:1px solid #f3f3f3;"
                    "border-radius:10px;} QSlider::handle:horizontal:focus{border-color:#5f636c;}").arg(groove, tracks[i]));
            }
        }
        updateToolbarColors();
        update();
    }

    void updateToolbarColors()
    {
        const bool dark = darkColor(m_color);
        QColor ink = dark ? QColor(255, 255, 255, 217) : QColor(14, 14, 14, 199);
        const bool focus = m_focusAction->isChecked();
        for (const auto &item : m_tools) {
            auto color = ink;
            if (focus && item.action != m_focusAction) color.setAlpha(45);
            item.button->setColors(color, m_color);
        }
        m_copyHex->setColors(ink, m_color);

        QColor muted = ink;
        if (focus) muted.setAlpha(42);
        const std::array<QPushButton *, 3> buttons{m_minimize, m_maximize, m_close};
        const std::array<QColor, 3> lights{QColor("#e8ae36"), QColor("#38b965"), QColor("#ee6264")};
        for (int i = 0; i < 3; ++i) {
            auto *button = buttons[i];
            const bool dots = m_captionStyle == 1;
            const bool linux = m_captionStyle == 2;
            const auto color = dots && !focus
                ? (m_colorfulCaption ? QColor::fromHsl((qMax(0, m_color.hslHue()) + 127 + i * 120) % 360, 166, dark ? 170 : 81) : lights[i])
                : muted;
            const auto background = dots || linux
                ? QStringLiteral("background:%1;border-radius:8px;").arg(dots ? color.name(QColor::HexArgb) : QStringLiteral("rgba(0,0,0,32)"))
                : QStringLiteral("background:transparent;border-radius:3px;");
            const auto foreground = dots ? QStringLiteral("transparent") : color.name(QColor::HexArgb);
            const auto captionStyle = QStringLiteral(
                "QPushButton{%1color:%2;border:0;font-family:'Segoe UI';font-size:%3px;}"
                "QPushButton:hover,QPushButton:focus{background:rgba(0,0,0,50);color:%4;}")
                .arg(background, foreground, linux || dots ? QStringLiteral("12") : QStringLiteral("18"), ink.name());
            button->setFixedSize(dots || linux ? 17 : 29, dots || linux ? 17 : 26);
            if (button->styleSheet() != captionStyle) button->setStyleSheet(captionStyle);
        }
    }

    void createShades(QVBoxLayout *root)
    {
        m_shadePanel = new QWidget(this);
        m_shadePanel->setObjectName(QStringLiteral("shadePanel"));
        m_shadePanel->setFixedHeight(69);
        auto *rows = new QVBoxLayout(m_shadePanel);
        rows->setContentsMargins(0, 0, 0, 0);
        rows->setSpacing(0);
        for (auto &shades : m_shades) {
            auto *row = new QHBoxLayout;
            row->setSpacing(0);
            for (auto &button : shades) {
                button = new ShadeButton(m_shadePanel);
                connect(button, &QPushButton::clicked, this, [this, button] { setColor(button->color()); });
                row->addWidget(button, 1);
            }
            rows->addLayout(row, 1);
        }
        root->addWidget(m_shadePanel);
        m_shadePanel->hide();
    }

    void updateEditorVisibility()
    {
        const bool focus = m_focusAction->isChecked();
        const bool showShades = m_shadeAction->isChecked() && !focus;
        const bool wasExpanded = minimumHeight() > 150;
        m_editor->setVisible(!focus);
        m_shadePanel->setVisible(showShades);
        setMinimumHeight(showShades ? 220 : 150);
        if (wasExpanded && !showShades && !isMaximized() && height() == 220) resize(width(), 150);
        updateShades();
        update();
    }

    void updateShades()
    {
        if (!m_shadeAction->isChecked() || m_focusAction->isChecked()) return;
        const auto wrapHue = [](int hue) { return (hue + 360) % 360; };
        const int hue = qMax(0, m_color.hslHue());
        const int saturation = m_color.hslSaturation();
        const int lightness = m_color.lightness();
        const int value = m_color.value();
        const int naturalDirection = hue < 60 || hue > 240 ? -1 : 1;
        const auto limit = [](int channel) { return qBound(0, channel, 255); };
        for (int i = 0; i < int(m_shades[0].size()); ++i) {
            const double natural = (i - 10.5) * .08;
            const auto tint = QColor::fromHsl(wrapHue(hue + (i - 10) * 10), saturation, lightness);
            const auto nuanced = QColor::fromHsv(wrapHue(hue + qRound(natural * 80)),
                limit(m_color.hsvSaturation() + qRound(naturalDirection * natural * .7 * 255)),
                limit(value - qRound(naturalDirection * natural * (natural < 0 ? .4 : .3) * 255)));
            const auto shade = QColor::fromHsl(hue, saturation, limit(lightness + qRound((i * .02 - .25) * 255)));
            m_shades[0][i]->setColor(tint, QStringLiteral("色相"));
            m_shades[1][i]->setColor(nuanced, QStringLiteral("自然色"));
            m_shades[2][i]->setColor(shade, QStringLiteral("明暗"));
        }
    }

    Qt::Edges resizeEdges(const QPoint &pos) const
    {
        Qt::Edges edges;
        if (isMaximized()) return edges;
        if (pos.x() < 4) edges |= Qt::LeftEdge;
        if (pos.x() >= width() - 4) edges |= Qt::RightEdge;
        if (pos.y() < 4) edges |= Qt::TopEdge;
        if (pos.y() >= height() - 5) edges |= Qt::BottomEdge;
        return edges;
    }

    void toggleMaximized()
    {
        if (isMaximized()) showNormal();
        else showMaximized();
    }

    void feedback(const QString &text)
    {
        if (isVisible()) QToolTip::showText(mapToGlobal(QPoint(width() / 2, height() - 18)), text, this, {}, 1500);
    }

    void copyColor(const QString &code)
    {
        QApplication::clipboard()->setText(code);
        feedback(QStringLiteral("已复制 %1").arg(code));
    }

    void createTray()
    {
        if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
        m_tray = new QSystemTrayIcon(windowIcon(), this);
        m_tray->setObjectName(QStringLiteral("colorPickerTray"));
        auto *menu = new QMenu(this);
        auto *show = menu->addAction(QStringLiteral("显示主窗口"), this, [this] { restoreWindow(); });
        show->setObjectName(QStringLiteral("trayShow"));
        auto *pick = menu->addAction(QStringLiteral("开始拾色"), this, [this] { beginPick(); });
        pick->setObjectName(QStringLiteral("trayPick"));
        if (m_desktop) {
            menu->addAction(QStringLiteral("快捷键设置"), this, [this] {
                if (m_picking || QApplication::activeModalWidget()) return;
                restoreWindow();
                showSettings(true);
            });
        }
        menu->addAction(QStringLiteral("复制 HEX 色值"), this, [this] { copyColor(hexCode(m_color)); });
        menu->addAction(QStringLiteral("颜色收藏本"), this, [this] {
            if (m_picking) return;
            restoreWindow();
            showFavorites();
        });
        menu->addSeparator();
        auto *exit = menu->addAction(QStringLiteral("退出拾色器"), qApp, &QCoreApplication::quit);
        exit->setObjectName(QStringLiteral("trayExit"));
        m_tray->setContextMenu(menu);
        connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) restoreWindow();
        });
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
            if (isVisible()) m_settings.setValue(QStringLiteral("windowGeometry"), saveGeometry());
        });
        QApplication::setQuitOnLastWindowClosed(false);
        updateTrayTooltip();
        m_tray->show();
    }

    void updateTrayTooltip()
    {
        if (m_tray)
            m_tray->setToolTip(QStringLiteral("拾色器 · %1\n点击显示窗口，右键打开菜单").arg(hexCode(m_color)));
    }

    void restoreWindow()
    {
        if (m_picking) return;
        if (auto *modal = QApplication::activeModalWidget()) {
            modal->raise();
            modal->activateWindow();
            return;
        }
        if (isMaximized()) showMaximized();
        else showNormal();
        raise();
        activateWindow();
    }

    void beginPick()
    {
        if (m_picking) return;
        PickStartupTiming timing;
        if (lcPickerPerformance().isDebugEnabled()) timing.timer.start();
        m_picking = true;
        QToolTip::hideText();
        const bool ownerVisible = isVisible();
        const QRect previewRect = ownerVisible && !isMinimized() ? geometry() : QRect();
        m_wasMaximized = isMaximized();
        m_previousQuitOnLastWindowClosed = QApplication::quitOnLastWindowClosed();
        QApplication::setQuitOnLastWindowClosed(false);
        hide();
        m_colorBeforePick = m_color;

        timing.delay = ownerVisible ? 120 : 32;
        QTimer::singleShot(timing.delay, Qt::PreciseTimer, this, [this, previewRect, timing]() mutable {
            if (timing.timer.isValid()) timing.captureStarted = timing.timer.elapsed();
            QList<CapturedScreen> captures;
            for (QScreen *screen : QGuiApplication::screens()) {
                QImage image = screen->grabWindow(0).toImage();
                if (!image.isNull()) captures.append({screen->geometry(), std::move(image)});
            }
            if (timing.timer.isValid()) timing.captureFinished = timing.timer.elapsed();
            if (captures.isEmpty()) {
                finishPick({});
                QMessageBox::warning(this, QStringLiteral("拾色失败"), QStringLiteral("无法读取屏幕，请重试。"));
                return;
            }

            auto *overlay = new ScreenPickOverlay(captures, [this](QColor color) {
                QTimer::singleShot(0, this, [this, color] { finishPick(color); });
            }, this, m_localKeys.value(QStringLiteral("pickConfirm")), m_localKeys.value(QStringLiteral("pickCancel")));
            if (timing.timer.isValid()) overlay->trackStartup(timing);
            if (m_realTime && previewRect.isValid()) {
                overlay->setLivePreview(previewRect, [this](const QColor &color) {
                    setColor(color, nullptr, false);
                    return grab();
                });
            }
            overlay->show();
            overlay->raise();
            overlay->activateWindow();
            overlay->setFocus();
        });
    }

    void finishPick(const QColor &color)
    {
        if (!m_picking) return;
        setColor(m_colorBeforePick, nullptr, false);
        if (color.isValid()) setColor(color);
        m_picking = false;
        if (m_wasMaximized) showMaximized();
        else showNormal();
        raise();
        activateWindow();
        QApplication::setQuitOnLastWindowClosed(m_previousQuitOnLastWindowClosed);
    }

    void persistPalettes()
    {
        PaletteBook::save(m_settings, m_palettes);
        m_settings.setValue(QStringLiteral("selectedPalette"), m_selectedPalette);
    }

    void saveCurrentColor()
    {
        auto &palette = m_palettes[m_selectedPalette];
        if (PaletteBook::addColor(palette, m_color)) {
            persistPalettes();
            if (m_book) m_book->refreshColors();
            feedback(QStringLiteral("已收藏到「%1」").arg(palette.name));
        } else {
            feedback(QStringLiteral("「%1」已收藏这个颜色").arg(palette.name));
        }
    }

    void showFavorites()
    {
        if (!m_book) {
            m_book = new PaletteBook(m_palettes, m_selectedPalette, [this] { return m_color; },
                [this](const QColor &color) { setColor(color); }, [this] { persistPalettes(); }, this);
            m_book->setSaveShortcut(m_localKeys.value(QStringLiteral("save")));
        }
        m_book->showNormal();
        m_book->raise();
        m_book->activateWindow();
    }

    QString shortcutConflict(const PickerPreferences &preferences) const
    {
        QHash<QString, QString> globalKeys;
        const auto addGlobal = [&globalKeys](const QKeySequence &key, const QString &name) {
            if (!key.isEmpty()) globalKeys.insert(key.toString(QKeySequence::PortableText), name);
        };
        addGlobal(preferences.shortcuts.show, QStringLiteral("呼出主窗口"));
        for (int slot = 0; slot < kColorSlotCount; ++slot) {
            const auto &colorKey = preferences.shortcuts.colors[slot];
            addGlobal(colorKey.pick, QStringLiteral("颜色槽 %1 取色").arg(slot + 1));
            addGlobal(colorKey.paste, QStringLiteral("颜色槽 %1 粘贴").arg(slot + 1));
        }

        auto mainKeys = globalKeys;
        auto pickerKeys = globalKeys;
        for (const auto &command : m_localCommands) {
            auto key = preferences.localKeys.value(command.id);
            if (key.isEmpty()) continue;
            if (command.pickerOnly && key[0].key() == Qt::Key_Enter)
                key = QKeySequence(QKeyCombination(key[0].keyboardModifiers() & ~Qt::KeypadModifier, Qt::Key_Return));
            auto &keys = command.pickerOnly ? pickerKeys : mainKeys;
            const auto combination = key.toString(QKeySequence::PortableText);
            const auto duplicate = keys.value(combination);
            if (!duplicate.isEmpty())
                return QStringLiteral("「%1」与「%2」使用了相同的快捷键 %3。")
                    .arg(command.label, duplicate, key.toString(QKeySequence::NativeText));
            keys.insert(combination, command.label);
        }
        return {};
    }

    void showSettings(bool openShortcuts = false)
    {
        QList<SettingsTool> tools;
        const QColor iconColor("#3b6e5e");
        for (const auto &tool : m_tools)
            tools.append({tool.id, tool.action->text(), tool.button->glyph(iconColor, Qt::white)});

        const PickerPreferences current{m_toolOrder, m_visibleTools, m_captionLeft,
            m_captionStyle, m_colorfulCaption, m_realTime, m_shortcuts, m_localKeys};
        SettingsDialog dialog(std::move(tools), current, kDefaultTools, m_color, this);
        QList<LocalShortcutOption> local;
        for (const auto &command : m_localCommands)
            local.append({command.id, command.label, m_localKeys.value(command.id), command.defaultKey});
        dialog.setShortcutContext(m_slotColors, m_shortcutStatus, local, [this](const PickerPreferences &preferences) {
            const auto conflict = shortcutConflict(preferences);
            if (!conflict.isEmpty()) return conflict;
            if (!m_desktop) return QString();
            const bool unchanged = preferences.shortcuts == m_shortcuts;
            const auto error = m_desktop->registerShortcuts(preferences.shortcuts, unchanged).join(QLatin1Char('\n'));
            if (unchanged || error.isEmpty()) {
                m_shortcutStatus = error;
                return QString();
            }
            return error;
        });
        if (openShortcuts) dialog.showShortcutsPage();
        // The settings editor needs to receive the same combinations as the global shortcuts.
        if (m_desktop) m_desktop->clearShortcuts();
        if (dialog.exec() != QDialog::Accepted) {
            if (m_desktop) restoreShortcuts();
            return;
        }

        const auto preferences = dialog.preferences();
        m_visibleTools = preferences.visibleTools;
        m_toolOrder = preferences.toolOrder;
        m_captionLeft = preferences.captionLeft;
        m_captionStyle = preferences.captionStyle;
        m_colorfulCaption = preferences.colorfulCaption;
        m_realTime = preferences.realTime;
        m_shortcuts = preferences.shortcuts;
        m_localKeys = preferences.localKeys;
        m_settings.setValue(QStringLiteral("globalShortcuts/show"), m_shortcuts.show.toString(QKeySequence::PortableText));
        for (int slot = 0; slot < kColorSlotCount; ++slot) {
            m_settings.setValue(QStringLiteral("globalShortcuts/pick%1").arg(slot + 1),
                m_shortcuts.colors[slot].pick.toString(QKeySequence::PortableText));
            m_settings.setValue(QStringLiteral("globalShortcuts/paste%1").arg(slot + 1),
                m_shortcuts.colors[slot].paste.toString(QKeySequence::PortableText));
        }
        for (const auto &command : m_localCommands) {
            const auto key = m_localKeys.value(command.id);
            m_settings.setValue(QStringLiteral("localShortcuts/") + command.id, key.toString(QKeySequence::PortableText));
            if (command.action) command.action->setShortcut(key);
        }
        if (m_book) m_book->setSaveShortcut(m_localKeys.value(QStringLiteral("save")));
        m_settings.setValue(QStringLiteral("toolbar"), m_visibleTools);
        m_settings.setValue(QStringLiteral("toolOrder"), m_toolOrder);
        m_settings.setValue(QStringLiteral("captionLeft"), m_captionLeft);
        m_settings.setValue(QStringLiteral("captionStyle"), m_captionStyle);
        m_settings.setValue(QStringLiteral("colorfulCaption"), m_colorfulCaption);
        m_settings.setValue(QStringLiteral("pickerRealTime"), m_realTime);
        rebuildToolbar();
        updateToolbarColors();
    }

    QSettings m_settings;
    QList<Palette> m_palettes;
    DesktopIntegration *m_desktop;
    GlobalShortcuts m_shortcuts;
    QList<LocalCommand> m_localCommands;
    QHash<QString, QKeySequence> m_localKeys;
    SlotColors m_slotColors{};
    QString m_shortcutStatus;
    QTimer m_pasteTimer;
    std::optional<PendingPaste> m_pendingPaste;
    int m_selectedPalette = 0;
    QPointer<PaletteBook> m_book;
    QColor m_color;
    QColor m_colorBeforePick;
    QMenu *m_menu = nullptr;
    QAction *m_pinAction = nullptr;
    QAction *m_shadeAction = nullptr;
    QAction *m_focusAction = nullptr;
    ToolButton *m_focusButton = nullptr;
    QWidget *m_header = nullptr;
    QHBoxLayout *m_headerLayout = nullptr;
    QList<Tool> m_tools;
    QStringList m_visibleTools;
    QStringList m_toolOrder;
    QPushButton *m_minimize = nullptr;
    QPushButton *m_maximize = nullptr;
    QPushButton *m_close = nullptr;
    QWidget *m_editor = nullptr;
    std::array<QSlider *, 3> m_sliders{};
    std::array<QLineEdit *, 3> m_values{};
    QLineEdit *m_hex = nullptr;
    ToolButton *m_copyHex = nullptr;
    QWidget *m_shadePanel = nullptr;
    std::array<std::array<ShadeButton *, 22>, 3> m_shades{};
    QSystemTrayIcon *m_tray = nullptr;
    QPoint m_dragOffset;
    int m_captionStyle = 0;
    bool m_captionLeft = false;
    bool m_colorfulCaption = false;
    bool m_realTime = true;
    bool m_editorStyled = false;
    bool m_darkEditor = false;
    bool m_dragging = false;
    bool m_picking = false;
    bool m_wasMaximized = false;
    bool m_previousQuitOnLastWindowClosed = true;
};
} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("拾色器"));
    QApplication::setOrganizationName(QStringLiteral("ColorPicker"));
    QApplication::setStyle(QStringLiteral("Fusion"));
#ifdef Q_OS_WIN
    DesktopIntegration desktop;
    if (desktop.state() == DesktopIntegration::State::AlreadyRunning) {
        desktop.requestActivation();
        return 0;
    }
    if (desktop.state() != DesktopIntegration::State::Ready) {
        QMessageBox::critical(nullptr, QStringLiteral("拾色器"), QStringLiteral("无法初始化 Windows 桌面集成。"));
        return 1;
    }
    PickerWindow window(QSettings::NativeFormat, &desktop);
#else
    PickerWindow window;
#endif
    QApplication::setWindowIcon(window.windowIcon());
    window.show();
    return app.exec();
}
