#include "settings_dialog.h"
#include "color_tools.h"

#include <QAbstractItemView>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMouseEvent>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <utility>

namespace {
const QColor kAccent("#176c55");
const QColor kText("#1b322b");
const QColor kMuted("#5e716a");
constexpr int kShortcutPage = 3;

const auto kSettingsStyle = QStringLiteral(R"(
    QDialog#pickerSettings { background: #f8faf9; color: #1b322b; }
    QToolTip { color: #19362c; background: #ffffff; border: 1px solid #c6d8d0; padding: 4px; }
    QWidget#settingsSidebar { background: #edf3f0; border-right: 1px solid #dce7e1; }
    QWidget#settingsFooter { background: #ffffff; border-top: 1px solid #dce7e1; }
    QWidget#settingsCard { background: #ffffff; border: 1px solid #dce7e1; border-radius: 12px; }
    QScrollArea#settingsAppearanceScroll, QScrollArea#settingsShortcutsScroll,
    QWidget#settingsAppearanceBody, QWidget#settingsShortcutsBody { background: #f8faf9; border: 0; }
    QWidget#settingsSectionLine { background: #e9efeb; }
    QLabel { color: #1b322b; background: transparent; font-size: 13px; }
    QLabel#settingsPageTitle { font-size: 24px; font-weight: 700; }
    QLabel#settingsBrand { font-size: 16px; font-weight: 700; }
    QLabel#settingsHeading { font-size: 14px; font-weight: 600; }
    QLabel#settingsHint { color: #5e716a; }
    QLabel#settingsColumn { color: #5e716a; font-size: 12px; font-weight: 600; }
    QLabel#settingsShortcutStatus {
        background: #fff6e8; color: #764820; border: 1px solid #e8d4b8;
        border-radius: 7px; padding: 7px 9px;
    }
    QLabel#settingsKey {
        color: #28493d; background: #f2f6f4; border: 1px solid #dce7e1;
        border-radius: 5px; padding: 3px 8px; font-size: 12px;
    }
    QPushButton {
        background: #ffffff; color: #254237; border: 1px solid #d2e0d9;
        border-radius: 7px; padding: 0 15px; min-height: 34px; font-size: 13px; font-weight: 600;
    }
    QPushButton:hover { background: #eef7f2; border-color: #b5d1c3; }
    QPushButton:pressed { background: #e0f0e7; }
    QPushButton:focus { border-color: #20795e; }
    QPushButton:disabled { color: #87978f; background: #f4f7f5; border-color: #e4ece6; }
    QPushButton[settingsNav="true"] {
        text-align: left; padding-left: 12px; min-height: 40px;
        color: #526b60; background: transparent; border-color: transparent;
        font-size: 14px;
    }
    QPushButton[settingsNav="true"]:hover { color: #245442; background: #e5eee8; }
    QPushButton[settingsNav="true"]:checked {
        color: #145c47; background: #d7ebdf; border-color: #c7e2d2; font-weight: 700;
    }
    QPushButton[settingsNav="true"]:focus { border-color: #278367; }
    QPushButton#restorePickerSettings { background: transparent; color: #526b60; border-color: transparent; }
    QPushButton#restorePickerSettings:hover { color: #175e49; background: #eff6f2; }
    QPushButton#restorePickerSettings:focus { border-color: #278367; }
    QPushButton#savePickerSettings { color: #ffffff; background: #176c55; border-color: #176c55; }
    QPushButton#savePickerSettings:hover { background: #218166; border-color: #218166; }
    QPushButton#savePickerSettings:pressed { background: #115640; }
    QPushButton#savePickerSettings:focus { border-color: #0d3e30; }
    QPushButton#settingsMove {
        min-height: 26px; min-width: 27px; padding: 0; border-radius: 6px;
    }
    QPushButton#settingsReference {
        color: #176c55; background: #ebf5ef; border-color: #d4e7dc; min-height: 30px;
        padding: 0 10px;
    }
    QPushButton#settingsReference:hover { background: #dcefe4; border-color: #b5d1c3; }
    QPushButton#settingsReference:focus { border-color: #278367; }
    QListWidget#toolbarSettings { background: transparent; border: 0; outline: 0; font-size: 13px; }
    QComboBox {
        background: #ffffff; color: #254237; min-width: 108px; min-height: 34px;
        border: 1px solid #d2e0d9; border-radius: 7px;
        padding: 0 33px 0 12px; font-size: 13px;
    }
    QComboBox:hover { background: #f2f8f4; border-color: #b5d1c3; }
    QComboBox:focus, QComboBox:on { border-color: #278367; }
    QComboBox::drop-down { width: 30px; border: 0; }
    QComboBox::down-arrow { image: none; }
    QComboBox QAbstractItemView {
        background: #ffffff; color: #254237; selection-color: #145c47; selection-background-color: #e4f2e9;
        border: 1px solid #c6d8d0; border-radius: 6px; padding: 3px; outline: 0;
    }
    QComboBox QAbstractItemView::item { padding: 7px 10px; min-height: 20px; }
    QKeySequenceEdit QLineEdit {
        color: #254237; background: #ffffff; border: 1px solid #d2e0d9; border-radius: 6px;
        min-height: 32px; padding: 0 8px; font-size: 12px;
    }
    QKeySequenceEdit QLineEdit:focus { border-color: #278367; background: #f2f8f4; }
    QScrollBar:vertical { width: 8px; background: transparent; margin: 3px 1px; }
    QScrollBar::handle:vertical { background: #bdd1c6; min-height: 24px; border-radius: 3px; }
    QScrollBar::handle:vertical:hover { background: #8eaa9d; }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)");

enum class Glyph { Toolbar, Appearance, Picker, Keys, About, Up, Down };

void drawChevron(QPainter &painter, const QPointF &center, bool up)
{
    const qreal direction = up ? -1 : 1;
    painter.drawPolyline(QPolygonF({
        center + QPointF(-3.5, -direction * 1.5),
        center + QPointF(0, direction * 2),
        center + QPointF(3.5, -direction * 1.5)
    }));
}

QIcon settingsIcon(Glyph glyph, const QColor &color = kAccent)
{
    QPixmap pixmap(40, 40);
    pixmap.setDevicePixelRatio(2);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (glyph) {
    case Glyph::Toolbar:
        painter.drawRoundedRect(QRectF(3, 4, 14, 12), 2, 2);
        painter.drawLine(QPointF(3.5, 8), QPointF(16.5, 8));
        painter.drawLine(QPointF(6, 12), QPointF(14, 12));
        break;
    case Glyph::Appearance:
        painter.drawRoundedRect(QRectF(3.5, 4.5, 13, 11), 2, 2);
        painter.drawLine(QPointF(8, 5), QPointF(8, 15));
        painter.drawLine(QPointF(8, 9), QPointF(16, 9));
        break;
    case Glyph::Picker:
        painter.drawLine(QPointF(5, 14), QPointF(13.5, 5.5));
        painter.drawLine(QPointF(5, 14), QPointF(4, 16));
        painter.drawLine(QPointF(4, 16), QPointF(6, 15));
        painter.drawLine(QPointF(6, 15), QPointF(15, 6));
        painter.drawLine(QPointF(11.5, 4), QPointF(16, 8.5));
        break;
    case Glyph::Keys:
        painter.drawRoundedRect(QRectF(3, 5.5, 14, 9), 2, 2);
        for (int x : {6, 10, 14}) painter.drawPoint(QPointF(x, 8.5));
        painter.drawLine(QPointF(7, 11.5), QPointF(13, 11.5));
        break;
    case Glyph::About:
        painter.drawEllipse(QRectF(3.5, 3.5, 13, 13));
        painter.drawPoint(QPointF(10, 7));
        painter.drawLine(QPointF(10, 9.5), QPointF(10, 13));
        break;
    case Glyph::Up:
    case Glyph::Down:
        drawChevron(painter, QPointF(10, 10), glyph == Glyph::Up);
        break;
    }
    painter.end();
    return QIcon(pixmap);
}

QLabel *label(const QString &text, const QString &role = {})
{
    auto *widget = new QLabel(text);
    widget->setObjectName(role);
    return widget;
}

QKeySequenceEdit *shortcutEditor(const QString &name, const QString &id)
{
    auto *input = new QKeySequenceEdit;
    input->setObjectName(id);
    input->setAccessibleName(name);
    input->setMaximumSequenceLength(1);
    input->setClearButtonEnabled(true);
    input->setMinimumWidth(100);
    if (auto *field = input->findChild<QLineEdit *>()) field->setPlaceholderText(QStringLiteral("按下快捷键"));
    return input;
}

QScrollArea *scrollablePage(QWidget *page, const QString &id, QWidget *parent)
{
    auto *scroll = new QScrollArea(parent);
    scroll->setObjectName(id);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(page);
    return scroll;
}

QWidget *sectionLine()
{
    auto *line = new QWidget;
    line->setObjectName(QStringLiteral("settingsSectionLine"));
    line->setFixedHeight(1);
    return line;
}

QVBoxLayout *pageLayout(QWidget *page, const QString &title, const QString &description)
{
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 23, 26, 20);
    layout->setSpacing(0);
    layout->addWidget(label(title, QStringLiteral("settingsPageTitle")));
    layout->addSpacing(5);
    auto *hint = label(description, QStringLiteral("settingsHint"));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addSpacing(18);
    return layout;
}

QVBoxLayout *cardLayout(QVBoxLayout *page)
{
    auto *card = new QWidget;
    card->setObjectName(QStringLiteral("settingsCard"));
    card->setAttribute(Qt::WA_StyledBackground);
    page->addWidget(card);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 0, 16, 0);
    layout->setSpacing(0);
    return layout;
}

void settingRow(QVBoxLayout *card, const QString &title, QWidget *control, const QString &hint = {})
{
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 10, 0, 10);
    row->setSpacing(14);
    auto *text = new QVBoxLayout;
    text->setSpacing(3);
    auto *heading = label(title, QStringLiteral("settingsHeading"));
    heading->setBuddy(control);
    control->setAccessibleName(title);
    text->addWidget(heading);
    if (!hint.isEmpty()) {
        auto *detail = label(hint, QStringLiteral("settingsHint"));
        detail->setWordWrap(true);
        text->addWidget(detail);
    }
    row->addLayout(text, 1);
    row->addWidget(control, 0, Qt::AlignVCenter);
    card->addLayout(row);
}

void paintSwitch(QPainter &painter, const QRectF &area, bool checked, bool enabled, bool focused = false)
{
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF track(area.center().x() - 17, area.center().y() - 9, 34, 18);
    if (focused) {
        painter.setPen(QPen(kAccent, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(track.adjusted(-3, -3, 3, 3), 12, 12);
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(checked ? (enabled ? kAccent : QColor("#93b9a7"))
                             : QColor(enabled ? "#a4b9ae" : "#ccd9d1"));
    painter.drawRoundedRect(track, 9, 9);
    painter.setBrush(QColor(enabled ? "#ffffff" : "#f3f6f4"));
    painter.drawEllipse(QRectF(track.left() + (checked ? 19 : 3), track.top() + 3, 12, 12));
}

class ToggleSwitch final : public QCheckBox {
public:
    ToggleSwitch()
    {
        setFixedSize(44, 26);
        setCursor(Qt::PointingHandCursor);
    }

protected:
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        paintSwitch(painter, rect(), isChecked(), isEnabled(), hasFocus());
    }
};

class SettingsCombo final : public QComboBox {
public:
    SettingsCombo()
    {
        setView(new QListView(this));
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(kMuted, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        drawChevron(painter, QPointF(width() - 15, height() / 2.0), view()->isVisible());
    }
};

class ToolListDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return QSize(230, 36);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem item(option);
        initStyleOption(&item, index);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const bool selected = item.state.testFlag(QStyle::State_Selected);
        const bool hovered = item.state.testFlag(QStyle::State_MouseOver);
        const auto row = item.rect.adjusted(2, 1, -2, -1);
        if (selected || hovered) {
            painter->setPen(selected && item.state.testFlag(QStyle::State_HasFocus) ? QPen(QColor("#96c6b1")) : QPen(Qt::NoPen));
            painter->setBrush(QColor(selected ? "#e6f3eb" : "#f0f6f2"));
            painter->drawRoundedRect(row, 7, 7);
        } else if (index.row() + 1 < index.model()->rowCount()) {
            painter->setPen(QColor("#edf2ef"));
            painter->drawLine(row.bottomLeft() + QPoint(8, 1), row.bottomRight() + QPoint(-8, 1));
        }

        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor("#9eb1a7"));
        for (int y : {-4, 0, 4}) {
            painter->drawEllipse(QPointF(row.left() + 9, row.center().y() + y), 1, 1);
            painter->drawEllipse(QPointF(row.left() + 13, row.center().y() + y), 1, 1);
        }
        const QRect icon(row.left() + 25, row.center().y() - 9, 18, 18);
        item.icon.paint(painter, icon);
        painter->setFont(item.font);
        painter->setPen(kText);
        const QRect text = row.adjusted(53, 0, -toggleArea(item.rect).width(), 0);
        painter->drawText(text, int(Qt::AlignLeft | Qt::AlignVCenter),
                          item.fontMetrics.elidedText(item.text, Qt::ElideRight, text.width()));
        paintSwitch(*painter, toggleArea(item.rect), item.checkState == Qt::Checked, true);
        painter->restore();
    }

    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease ||
            event->type() == QEvent::MouseButtonDblClick) {
            const auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() != Qt::LeftButton || !toggleArea(option.rect).contains(mouse->position().toPoint()))
                return false;
            if (event->type() != QEvent::MouseButtonRelease) return true;
        } else if (event->type() == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent *>(event)->key();
            if (key != Qt::Key_Space && key != Qt::Key_Select) return false;
        } else {
            return false;
        }
        const bool wasChecked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
        return model->setData(index, wasChecked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
    }

private:
    static QRect toggleArea(const QRect &row) { return row.adjusted(row.width() - 62, 0, -4, 0); }
};

class CaptionPreview final : public QWidget {
public:
    explicit CaptionPreview(QColor color) : m_color(std::move(color))
    {
        setFixedHeight(121);
        setAccessibleName(QStringLiteral("窗口按钮预览"));
    }

    void setOptions(bool left, int style, bool colorful)
    {
        m_left = left;
        m_style = style;
        m_colorful = colorful;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal extent = qMin(310, width() - 16);
        const QRectF frame((width() - extent) / 2, 8, extent, 101);
        QPainterPath border;
        border.addRoundedRect(frame, 9, 9);
        painter.setClipPath(border);
        painter.fillRect(frame, m_color);
        painter.fillRect(QRectF(frame.topLeft(), QSizeF(extent, 25)), QColor(0, 0, 0, 35));
        const bool dark = darkColor(m_color);
        const QColor ink = dark ? QColor("#ffffff") : QColor("#242a28");
        painter.setPen(QPen(ink, 1.2, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        const std::array<QColor, 3> lights{QColor("#e8ae36"), QColor("#38b965"), QColor("#ee6264")};
        for (int i = 0; i < 3; ++i) {
            const qreal x = m_left ? frame.left() + 15 + ((i + 1) % 3) * 16 : frame.right() - 48 + i * 17;
            const qreal y = frame.top() + 12.5;
            if (m_style == 1) {
                const auto color = m_colorful
                    ? QColor::fromHsl((qMax(0, m_color.hslHue()) + 127 + i * 120) % 360, 166, dark ? 170 : 81)
                    : lights[i];
                painter.setPen(Qt::NoPen);
                painter.setBrush(color);
                painter.drawEllipse(QPointF(x, y), 4.2, 4.2);
            } else {
                if (m_style == 2) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(QColor(0, 0, 0, 45));
                    painter.drawEllipse(QPointF(x, y), 6.5, 6.5);
                }
                painter.setPen(QPen(ink, 1.1, Qt::SolidLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                if (i == 0) painter.drawLine(QPointF(x - 3, y), QPointF(x + 3, y));
                else if (i == 1) painter.drawRect(QRectF(x - 2.6, y - 2.6, 5.2, 5.2));
                else {
                    painter.drawLine(QPointF(x - 2.5, y - 2.5), QPointF(x + 2.5, y + 2.5));
                    painter.drawLine(QPointF(x - 2.5, y + 2.5), QPointF(x + 2.5, y - 2.5));
                }
            }
        }
        const std::array<QColor, 3> tracks{QColor("#ff5739"), QColor("#69c33b"), QColor("#41a5e1")};
        const std::array<int, 3> channels{m_color.red(), m_color.green(), m_color.blue()};
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < 3; ++i) {
            const qreal y = frame.top() + 37 + i * 19;
            const QRectF track(frame.left() + 13, y, extent - 99, 5);
            const qreal position = track.width() * channels[i] / 255.0;
            painter.setBrush(dark ? QColor(255, 255, 255, 90) : QColor(0, 0, 0, 60));
            painter.drawRoundedRect(track, 2.5, 2.5);
            painter.setBrush(tracks[i]);
            painter.drawRoundedRect(QRectF(track.topLeft(), QSizeF(position, 5)), 2.5, 2.5);
            painter.setBrush(Qt::white);
            painter.drawEllipse(QPointF(track.left() + position, track.center().y()), 4.7, 4.7);
        }
        painter.setPen(ink);
        painter.drawText(QRectF(frame.right() - 75, frame.bottom() - 30, 64, 20), Qt::AlignCenter, hexCode(m_color));
        painter.setClipping(false);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 38), 1));
        painter.drawPath(border);
    }

private:
    QColor m_color;
    bool m_left = false;
    int m_style = 0;
    bool m_colorful = false;
};
} // namespace

SettingsDialog::SettingsDialog(QList<SettingsTool> tools, const PickerPreferences &current,
                               const QStringList &defaultTools, const QColor &currentColor, QWidget *parent)
    : QDialog(parent), m_tools(std::move(tools))
{
    setWindowTitle(QStringLiteral("拾色器设置"));
    setObjectName(QStringLiteral("pickerSettings"));
    const QIcon appIcon = parent ? parent->windowIcon() : windowIcon();
    setWindowIcon(appIcon);
    setMinimumSize(620, 430);
    const auto available = (parent ? parent->screen() : screen())->availableSize() - QSize(24, 46);
    resize(QSize(720, 534).boundedTo(available).expandedTo(minimumSize()));
    setStyleSheet(kSettingsStyle);
    QPalette settingsPalette = palette();
    settingsPalette.setColor(QPalette::Highlight, kAccent);
    settingsPalette.setColor(QPalette::HighlightedText, Qt::white);
    setPalette(settingsPalette);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto *body = new QHBoxLayout;
    body->setSpacing(0);
    root->addLayout(body, 1);

    auto *sidebar = new QWidget(this);
    sidebar->setAttribute(Qt::WA_StyledBackground);
    sidebar->setObjectName(QStringLiteral("settingsSidebar"));
    sidebar->setFixedWidth(166);
    auto *navigation = new QVBoxLayout(sidebar);
    navigation->setContentsMargins(13, 22, 13, 12);
    navigation->setSpacing(5);
    auto *brand = new QHBoxLayout;
    brand->setContentsMargins(4, 0, 0, 0);
    brand->setSpacing(9);
    auto *brandIcon = new QLabel;
    brandIcon->setFixedSize(32, 32);
    brandIcon->setAlignment(Qt::AlignCenter);
    brandIcon->setPixmap(appIcon.pixmap(QSize(32, 32), devicePixelRatioF()));
    brand->addWidget(brandIcon);
    brand->addWidget(label(QStringLiteral("拾色器"), QStringLiteral("settingsBrand")), 1);
    navigation->addLayout(brand);
    navigation->addSpacing(18);
    body->addWidget(sidebar);

    m_pages = new QStackedWidget(this);
    body->addWidget(m_pages, 1);
    m_pages->addWidget(createToolbarPage());
    m_pages->addWidget(scrollablePage(createAppearancePage(currentColor), QStringLiteral("settingsAppearanceScroll"), m_pages));
    m_pages->addWidget(createPickerPage());
    m_shortcutsScroll = scrollablePage(createShortcutsPage(), QStringLiteral("settingsShortcutsScroll"), m_pages);
    m_pages->addWidget(m_shortcutsScroll);
    m_pages->addWidget(createAboutPage(appIcon));

    auto *navGroup = new QButtonGroup(this);
    const std::array<QString, 5> names{QStringLiteral("工具栏"), QStringLiteral("外观"),
        QStringLiteral("屏幕拾色"), QStringLiteral("快捷键"), QStringLiteral("关于")};
    const std::array<Glyph, 5> glyphs{Glyph::Toolbar, Glyph::Appearance, Glyph::Picker, Glyph::Keys, Glyph::About};
    for (int i = 0; i < int(names.size()); ++i) {
        auto *button = new QPushButton(settingsIcon(glyphs[i]), names[i], sidebar);
        button->setObjectName(QStringLiteral("settingsNav%1").arg(i));
        button->setProperty("settingsNav", true);
        button->setIconSize(QSize(18, 18));
        button->setCursor(Qt::PointingHandCursor);
        button->setAutoDefault(false);
        button->setCheckable(true);
        navGroup->addButton(button, i);
        navigation->addWidget(button);
        if (i == kShortcutPage) m_shortcutNav = button;
    }
    navGroup->button(0)->setChecked(true);
    connect(navGroup, &QButtonGroup::idClicked, m_pages, &QStackedWidget::setCurrentIndex);
    navigation->addStretch();

    auto *footer = new QWidget(this);
    footer->setAttribute(Qt::WA_StyledBackground);
    footer->setObjectName(QStringLiteral("settingsFooter"));
    auto *actions = new QHBoxLayout(footer);
    actions->setContentsMargins(19, 11, 21, 11);
    actions->setSpacing(9);
    auto *reset = new QPushButton(QStringLiteral("恢复默认设置"), footer);
    reset->setObjectName(QStringLiteral("restorePickerSettings"));
    auto *cancel = new QPushButton(QStringLiteral("取消"), footer);
    cancel->setObjectName(QStringLiteral("cancelPickerSettings"));
    auto *save = new QPushButton(QStringLiteral("保存设置"), footer);
    save->setObjectName(QStringLiteral("savePickerSettings"));
    for (auto *button : {reset, cancel, save}) button->setCursor(Qt::PointingHandCursor);
    reset->setAutoDefault(false);
    cancel->setAutoDefault(false);
    save->setDefault(true);
    actions->addWidget(reset);
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(save);
    root->addWidget(footer);

    QStringList defaultOrder = defaultTools;
    for (const auto &tool : m_tools)
        if (!defaultOrder.contains(tool.id)) defaultOrder.append(tool.id);
    connect(reset, &QPushButton::clicked, this, [this, defaultOrder, defaultTools] {
        load({defaultOrder, defaultTools});
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(save, &QPushButton::clicked, this, [this] {
        if (m_validateShortcuts) {
            const auto error = m_validateShortcuts(preferences());
            m_shortcutStatus->setText(error);
            m_shortcutStatus->setVisible(!error.isEmpty());
            if (!error.isEmpty()) {
                showShortcutsPage();
                m_shortcutsScroll->ensureWidgetVisible(m_shortcutStatus);
                return;
            }
        }
        accept();
    });
    load(current);
}

void SettingsDialog::showShortcutsPage()
{
    m_shortcutNav->click();
}

QWidget *SettingsDialog::createToolbarPage()
{
    auto *page = new QWidget;
    auto *layout = pageLayout(page, QStringLiteral("工具栏"), QStringLiteral("拖动工具调整顺序，用右侧开关控制显示。"));
    auto *card = cardLayout(layout);
    card->setContentsMargins(10, 6, 10, 6);
    auto *header = new QHBoxLayout;
    header->setContentsMargins(10, 0, 8, 0);
    header->setSpacing(5);
    header->addWidget(label(QStringLiteral("工具"), QStringLiteral("settingsColumn")));
    header->addStretch();
    const auto moveButton = [this, header](int direction, const QString &name, Glyph glyph, const QString &id) {
        auto *button = new QPushButton(settingsIcon(glyph), QString());
        button->setObjectName(QStringLiteral("settingsMove"));
        button->setProperty("moveDirection", id);
        button->setToolTip(name);
        button->setAccessibleName(name);
        button->setIconSize(QSize(16, 16));
        button->setCursor(Qt::PointingHandCursor);
        button->setAutoDefault(false);
        header->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, direction] { moveTool(direction); });
        return button;
    };
    auto *up = moveButton(-1, QStringLiteral("上移所选工具"), Glyph::Up, QStringLiteral("up"));
    auto *down = moveButton(1, QStringLiteral("下移所选工具"), Glyph::Down, QStringLiteral("down"));
    auto *show = label(QStringLiteral("显示"), QStringLiteral("settingsColumn"));
    show->setFixedWidth(44);
    show->setAlignment(Qt::AlignCenter);
    header->addSpacing(4);
    header->addWidget(show);
    card->addLayout(header);
    card->addSpacing(4);

    m_toolList = new QListWidget(page);
    m_toolList->setObjectName(QStringLiteral("toolbarSettings"));
    m_toolList->setAccessibleName(QStringLiteral("工具顺序与可见性"));
    m_toolList->setItemDelegate(new ToolListDelegate(m_toolList));
    m_toolList->setDragDropMode(QAbstractItemView::InternalMove);
    m_toolList->setDefaultDropAction(Qt::MoveAction);
    m_toolList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_toolList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_toolList->setUniformItemSizes(true);
    m_toolList->setMouseTracking(true);
    card->addWidget(m_toolList, 1);
    layout->setStretchFactor(card->parentWidget(), 1);

    const auto updateMoveButtons = [this, up, down] {
        const int row = m_toolList->currentRow();
        up->setEnabled(row > 0);
        down->setEnabled(row >= 0 && row < m_toolList->count() - 1);
    };
    connect(m_toolList, &QListWidget::currentRowChanged, this, updateMoveButtons);
    connect(m_toolList->model(), &QAbstractItemModel::rowsMoved, this, updateMoveButtons);
    updateMoveButtons();
    return page;
}

QWidget *SettingsDialog::createAppearancePage(const QColor &currentColor)
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("settingsAppearanceBody"));
    page->setAttribute(Qt::WA_StyledBackground);
    auto *layout = pageLayout(page, QStringLiteral("外观"), QStringLiteral("调整主窗口按钮的位置、样式与配色。"));
    auto *options = cardLayout(layout);

    m_position = new SettingsCombo;
    m_position->setObjectName(QStringLiteral("captionPosition"));
    m_position->addItems({QStringLiteral("右侧"), QStringLiteral("左侧")});
    settingRow(options, QStringLiteral("按钮位置"), m_position);
    options->addWidget(sectionLine());
    m_style = new SettingsCombo;
    m_style->setObjectName(QStringLiteral("captionStyle"));
    m_style->addItems({QStringLiteral("Windows"), QStringLiteral("macOS"), QStringLiteral("Linux")});
    settingRow(options, QStringLiteral("按钮样式"), m_style);
    options->addWidget(sectionLine());
    m_colorful = new ToggleSwitch;
    m_colorful->setObjectName(QStringLiteral("captionColorful"));
    settingRow(options, QStringLiteral("按钮随当前颜色变化"), m_colorful, QStringLiteral("仅适用于 macOS 按钮样式"));

    layout->addSpacing(14);
    auto *previewCard = cardLayout(layout);
    previewCard->addSpacing(11);
    previewCard->addWidget(label(QStringLiteral("主窗口预览"), QStringLiteral("settingsHeading")));
    auto *preview = new CaptionPreview(currentColor);
    previewCard->addWidget(preview);
    layout->addStretch();

    const auto updatePreview = [this, preview] {
        m_colorful->setEnabled(m_style->currentIndex() == 1);
        preview->setOptions(m_position->currentIndex() == 1, m_style->currentIndex(), m_colorful->isChecked());
    };
    connect(m_position, &QComboBox::currentIndexChanged, this, updatePreview);
    connect(m_style, &QComboBox::currentIndexChanged, this, updatePreview);
    connect(m_colorful, &QCheckBox::toggled, this, updatePreview);
    updatePreview();
    return page;
}

QWidget *SettingsDialog::createPickerPage()
{
    auto *page = new QWidget;
    auto *layout = pageLayout(page, QStringLiteral("屏幕拾色"), QStringLiteral("拾色时，放大镜会显示光标附近的像素。"));
    auto *options = cardLayout(layout);
    m_realTime = new ToggleSwitch;
    m_realTime->setObjectName(QStringLiteral("pickerRealTime"));
    settingRow(options, QStringLiteral("实时颜色预览"), m_realTime,
               QStringLiteral("在主窗口同步显示光标下的颜色。"));

    layout->addSpacing(14);
    auto *keys = cardLayout(layout);
    const auto keyRow = [keys](const QString &action, const QString &mouse, const QString &keyboard) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 11, 0, 11);
        row->setSpacing(6);
        row->addWidget(label(action, QStringLiteral("settingsHeading")), 1);
        row->addWidget(label(mouse, QStringLiteral("settingsKey")));
        auto *hint = label(keyboard, QStringLiteral("settingsKey"));
        row->addWidget(hint);
        keys->addLayout(row);
        return hint;
    };
    m_confirmHint = keyRow(QStringLiteral("确认选色"), QStringLiteral("左键"), QStringLiteral("Enter"));
    keys->addWidget(sectionLine());
    m_cancelHint = keyRow(QStringLiteral("取消拾色"), QStringLiteral("右键"), QStringLiteral("Esc"));
    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::createShortcutsPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("settingsShortcutsBody"));
    page->setAttribute(Qt::WA_StyledBackground);
    auto *layout = pageLayout(page, QStringLiteral("快捷键"),
        QStringLiteral("点击输入框后按下新组合键，清空即可停用。"));
    m_shortcutStatus = label({}, QStringLiteral("settingsShortcutStatus"));
    m_shortcutStatus->setTextFormat(Qt::PlainText);
    m_shortcutStatus->setWordWrap(true);
    m_shortcutStatus->hide();
    layout->addWidget(m_shortcutStatus);

    auto *card = cardLayout(layout);
    card->setContentsMargins(13, 12, 13, 12);
    card->addWidget(label(QStringLiteral("全局快捷键"), QStringLiteral("settingsHeading")));
    m_showKey = shortcutEditor(QStringLiteral("呼出主窗口"), QStringLiteral("shortcutShow"));
    settingRow(card, QStringLiteral("呼出主窗口"), m_showKey);
    card->addWidget(sectionLine());
    card->addSpacing(10);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(9);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(2, 1);
    grid->addWidget(label(QStringLiteral("颜色槽"), QStringLiteral("settingsColumn")), 0, 0);
    grid->addWidget(label(QStringLiteral("取色键"), QStringLiteral("settingsColumn")), 0, 1);
    grid->addWidget(label(QStringLiteral("粘贴键"), QStringLiteral("settingsColumn")), 0, 2);
    card->addLayout(grid);
    for (int slot = 0; slot < kColorSlotCount; ++slot) {
        const auto title = QStringLiteral("颜色槽 %1").arg(slot + 1);
        auto *identity = new QHBoxLayout;
        identity->setSpacing(7);
        auto *swatch = new QWidget;
        swatch->setAttribute(Qt::WA_StyledBackground);
        swatch->setFixedSize(13, 13);
        m_slotSwatches[slot] = swatch;
        identity->addWidget(swatch, 0, Qt::AlignVCenter);
        auto *slotInfo = new QVBoxLayout;
        slotInfo->setSpacing(2);
        slotInfo->addWidget(label(title, QStringLiteral("settingsHeading")));
        m_slotHex[slot] = label(QStringLiteral("未取色"), QStringLiteral("settingsHint"));
        slotInfo->addWidget(m_slotHex[slot]);
        identity->addLayout(slotInfo);
        identity->addStretch();
        grid->addLayout(identity, slot + 1, 0);
        m_pickKeys[slot] = shortcutEditor(title + QStringLiteral("取色键"), QStringLiteral("slotPick%1").arg(slot + 1));
        m_pasteKeys[slot] = shortcutEditor(title + QStringLiteral("粘贴键"), QStringLiteral("slotPaste%1").arg(slot + 1));
        grid->addWidget(m_pickKeys[slot], slot + 1, 1);
        grid->addWidget(m_pasteKeys[slot], slot + 1, 2);
    }
    layout->addSpacing(11);
    auto *hint = label(QStringLiteral("取色键读光标下的像素。粘贴键将对应的 HEX 色值输入当前窗口。"), QStringLiteral("settingsHint"));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addSpacing(14);
    auto *local = cardLayout(layout);
    local->setContentsMargins(13, 12, 13, 12);
    local->addWidget(label(QStringLiteral("应用内快捷键"), QStringLiteral("settingsHeading")));
    local->addSpacing(8);
    m_localKeyGrid = new QGridLayout;
    m_localKeyGrid->setHorizontalSpacing(12);
    m_localKeyGrid->setVerticalSpacing(7);
    m_localKeyGrid->setColumnStretch(0, 1);
    m_localKeyGrid->setColumnStretch(1, 1);
    local->addLayout(m_localKeyGrid);
    layout->addStretch();
    return page;
}

void SettingsDialog::setShortcutContext(const SlotColors &colors, const QString &status,
                                        const QList<LocalShortcutOption> &localKeys,
                                        std::function<QString(const PickerPreferences &)> validate)
{
    m_validateShortcuts = std::move(validate);
    m_localKeys = localKeys;
    int row = 0;
    for (const auto &key : m_localKeys) {
        auto *editor = shortcutEditor(key.label, QStringLiteral("localShortcut_") + key.id);
        editor->setKeySequence(key.key);
        m_localKeyGrid->addWidget(label(key.label), row, 0);
        m_localKeyGrid->addWidget(editor, row++, 1);
        m_localEditors.insert(key.id, editor);
        QLabel *hint = key.id == QStringLiteral("pickConfirm") ? m_confirmHint :
            key.id == QStringLiteral("pickCancel") ? m_cancelHint : nullptr;
        if (hint) {
            const auto updateHint = [hint](const QKeySequence &sequence) {
                hint->setText(sequence.isEmpty() ? QStringLiteral("按键已停用") : sequence.toString(QKeySequence::NativeText));
            };
            connect(editor, &QKeySequenceEdit::keySequenceChanged, this, updateHint);
            updateHint(key.key);
        }
    }
    for (int slot = 0; slot < kColorSlotCount; ++slot) {
        const bool saved = colors[slot].isValid();
        const auto value = saved ? hexCode(colors[slot]) : QStringLiteral("未取色");
        m_slotHex[slot]->setText(value);
        m_slotSwatches[slot]->setStyleSheet(QStringLiteral(
            "background:%1;border:1px solid #b7c9bf;border-radius:4px;")
            .arg(saved ? value : QStringLiteral("#e4eee8")));
    }
    m_shortcutStatus->setText(status);
    m_shortcutStatus->setVisible(!status.isEmpty());
}

QWidget *SettingsDialog::createAboutPage(const QIcon &icon)
{
    auto *page = new QWidget;
    auto *layout = pageLayout(page, QStringLiteral("关于"), QStringLiteral("应用信息与项目参考。"));
    auto *card = cardLayout(layout);
    auto *brand = new QHBoxLayout;
    brand->setContentsMargins(0, 16, 0, 16);
    brand->setSpacing(12);
    auto *mark = new QLabel;
    mark->setFixedSize(45, 45);
    mark->setAlignment(Qt::AlignCenter);
    mark->setPixmap(icon.pixmap(QSize(45, 45), devicePixelRatioF()));
    brand->addWidget(mark);
    auto *brandText = new QVBoxLayout;
    brandText->setSpacing(3);
    brandText->addWidget(label(QStringLiteral("拾色器"), QStringLiteral("settingsBrand")));
    brandText->addWidget(label(QStringLiteral("Windows 桌面颜色工具"), QStringLiteral("settingsHint")));
    brand->addLayout(brandText);
    brand->addStretch();
    card->addLayout(brand);
    card->addWidget(sectionLine());
    auto *author = label(QStringLiteral("淡水千痕"), QStringLiteral("settingsAuthor"));
    settingRow(card, QStringLiteral("作者"), author);
    author->setAccessibleName(QStringLiteral("淡水千痕"));
    card->addWidget(sectionLine());
    settingRow(card, QStringLiteral("Qt 版本"), label(QString::fromLatin1(qVersion()), QStringLiteral("settingsHint")));
    card->addWidget(sectionLine());

    auto *reference = new QPushButton(QStringLiteral("Colorpicker 2.3.0 ↗"));
    reference->setObjectName(QStringLiteral("settingsReference"));
    reference->setAutoDefault(false);
    reference->setCursor(Qt::PointingHandCursor);
    connect(reference, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/Toinane/colorpicker")));
    });
    settingRow(card, QStringLiteral("参考项目"), reference);
    reference->setAccessibleName(QStringLiteral("打开参考项目 Colorpicker 2.3.0"));
    layout->addStretch();
    return page;
}

void SettingsDialog::load(const PickerPreferences &preferences)
{
    m_toolList->clear();
    for (const auto &id : preferences.toolOrder) {
        const auto tool = std::find_if(m_tools.cbegin(), m_tools.cend(), [&id](const SettingsTool &item) {
            return item.id == id;
        });
        if (tool == m_tools.cend()) continue;
        auto *row = new QListWidgetItem(tool->icon, tool->label, m_toolList);
        row->setData(Qt::UserRole, id);
        row->setFlags(row->flags() & ~Qt::ItemIsDropEnabled);
        row->setCheckState(preferences.visibleTools.contains(id) ? Qt::Checked : Qt::Unchecked);
    }
    if (m_toolList->count() > 0) m_toolList->setCurrentRow(0);
    m_position->setCurrentIndex(preferences.captionLeft ? 1 : 0);
    m_style->setCurrentIndex(preferences.captionStyle);
    m_colorful->setChecked(preferences.colorfulCaption);
    m_realTime->setChecked(preferences.realTime);
    for (int slot = 0; slot < kColorSlotCount; ++slot) {
        m_pickKeys[slot]->setKeySequence(preferences.shortcuts.colors[slot].pick);
        m_pasteKeys[slot]->setKeySequence(preferences.shortcuts.colors[slot].paste);
    }
    m_showKey->setKeySequence(preferences.shortcuts.show);
    for (const auto &key : m_localKeys)
        m_localEditors.value(key.id)->setKeySequence(preferences.localKeys.value(key.id, key.defaultKey));
}

PickerPreferences SettingsDialog::preferences() const
{
    PickerPreferences result;
    for (int i = 0; i < m_toolList->count(); ++i) {
        const auto *item = m_toolList->item(i);
        const auto id = item->data(Qt::UserRole).toString();
        result.toolOrder.append(id);
        if (item->checkState() == Qt::Checked) result.visibleTools.append(id);
    }
    result.captionLeft = m_position->currentIndex() == 1;
    result.captionStyle = m_style->currentIndex();
    result.colorfulCaption = m_colorful->isChecked();
    result.realTime = m_realTime->isChecked();
    for (int slot = 0; slot < kColorSlotCount; ++slot)
        result.shortcuts.colors[slot] = {m_pickKeys[slot]->keySequence(), m_pasteKeys[slot]->keySequence()};
    result.shortcuts.show = m_showKey->keySequence();
    for (const auto &key : m_localKeys)
        result.localKeys.insert(key.id, m_localEditors.value(key.id)->keySequence());
    return result;
}

void SettingsDialog::moveTool(int step)
{
    const int row = m_toolList->currentRow();
    const int next = row + step;
    if (row < 0 || next < 0 || next >= m_toolList->count()) return;
    auto *item = m_toolList->takeItem(row);
    m_toolList->insertItem(next, item);
    m_toolList->setCurrentItem(item);
    m_toolList->scrollToItem(item);
}
