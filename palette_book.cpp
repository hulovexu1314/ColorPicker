#include "palette_book.h"
#include "color_tools.h"

#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

QList<Palette> PaletteBook::load(QSettings &settings)
{
    const auto data = QJsonDocument::fromJson(settings.value(QStringLiteral("palettes")).toByteArray());
    QList<Palette> palettes;
    for (const auto &entry : data.array()) {
        const auto object = entry.toObject();
        const auto name = object.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) continue;
        Palette palette{name, {}};
        for (const auto &value : object.value(QStringLiteral("colors")).toArray())
            addColor(palette, parseHex(value.toString()));
        palettes.append(palette);
    }
    if (!palettes.isEmpty()) return palettes;

    Palette favorites{QStringLiteral("收藏"), {}};
    const auto legacy = QJsonDocument::fromJson(settings.value(QStringLiteral("favorites")).toByteArray());
    for (const auto &value : legacy.array()) addColor(favorites, parseHex(value.toString()));
    return {
        favorites,
        {QStringLiteral("鲜明"), {QStringLiteral("#2196F3"), QStringLiteral("#00BCD4"),
          QStringLiteral("#4CAF50"), QStringLiteral("#8BC34A"), QStringLiteral("#FFEB3B"),
          QStringLiteral("#FF9800"), QStringLiteral("#FF5722"), QStringLiteral("#F44336"),
          QStringLiteral("#673AB7"), QStringLiteral("#3F51B5"), QStringLiteral("#607D8B")}},
        {QStringLiteral("柔和"), {QStringLiteral("#7E93C8"), QStringLiteral("#8FC1E2"),
          QStringLiteral("#AFBBE3"), QStringLiteral("#EFCAC4"), QStringLiteral("#E19494"),
          QStringLiteral("#F8AF85"), QStringLiteral("#F9C48C"), QStringLiteral("#C2BB9B"),
          QStringLiteral("#B0D9CD"), QStringLiteral("#6B8790"), QStringLiteral("#AC94C9")}}
    };
}

void PaletteBook::save(QSettings &settings, const QList<Palette> &palettes)
{
    QJsonArray data;
    for (const auto &palette : palettes) {
        data.append(QJsonObject{
            {QStringLiteral("name"), palette.name},
            {QStringLiteral("colors"), QJsonArray::fromStringList(palette.colors)}
        });
    }
    settings.setValue(QStringLiteral("palettes"), QJsonDocument(data).toJson(QJsonDocument::Compact));
}

bool PaletteBook::addColor(Palette &palette, const QColor &color)
{
    if (!color.isValid()) return false;
    const auto code = hexCode(color);
    if (palette.colors.contains(code)) return false;
    palette.colors.append(code);
    return true;
}

PaletteBook::PaletteBook(QList<Palette> &palettes, int &selected,
                         std::function<QColor()> currentColor, std::function<void(QColor)> applyColor,
                         std::function<void()> save, QWidget *parent)
    : QDialog(parent), m_palettes(palettes), m_selected(selected),
      m_currentColor(std::move(currentColor)), m_applyColor(std::move(applyColor)),
      m_save(std::move(save)), m_paletteList(new QListWidget(this)), m_colorList(new QListWidget(this))
{
    setWindowTitle(QStringLiteral("颜色收藏本"));
    setObjectName(QStringLiteral("paletteBook"));
    setWindowFlags(Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setAttribute(Qt::WA_DeleteOnClose);
    setMinimumSize(360, 285);
    resize(365, 400);
    setStyleSheet(QStringLiteral(
        "QWidget#bookBody{background:#484d56;color:#f3f4f6}"
        "QListWidget{background:#484d56;color:#f3f4f6;selection-color:#f3f4f6;border:0;outline:0}"
        "QListWidget#palettes{background:#3b3f48;padding:6px}"
        "QListWidget#palettes::item{padding:9px 4px;margin:2px 0;border-radius:10px}"
        "QListWidget#palettes::item:selected,QListWidget#swatches::item:selected{background:#666e7c}"
        "QListWidget::item:hover{background:#555c68}"
        "QPushButton{background:#383d46;color:#f3f4f6;border:1px solid #737985;"
        "border-radius:6px;padding:5px 9px} QPushButton:hover{background:#5a626e}"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto *body = new QWidget(this);
    body->setObjectName(QStringLiteral("bookBody"));
    auto *columns = new QHBoxLayout(body);
    columns->setContentsMargins(0, 0, 8, 8);
    columns->setSpacing(8);
    root->addWidget(body);

    auto *left = new QVBoxLayout;
    m_paletteList->setObjectName(QStringLiteral("palettes"));
    m_paletteList->setAccessibleName(QStringLiteral("调色板"));
    m_paletteList->setFixedWidth(89);
    m_paletteList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_paletteList->setContextMenuPolicy(Qt::CustomContextMenu);
    left->addWidget(m_paletteList, 1);
    auto *newPalette = new QPushButton(QStringLiteral("＋ 分类"), body);
    left->addWidget(newPalette);
    columns->addLayout(left);

    auto *right = new QVBoxLayout;
    m_colorList->setObjectName(QStringLiteral("swatches"));
    m_colorList->setAccessibleName(QStringLiteral("收藏颜色"));
    m_colorList->setViewMode(QListView::IconMode);
    m_colorList->setMovement(QListView::Static);
    m_colorList->setResizeMode(QListView::Adjust);
    m_colorList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_colorList->setIconSize(QSize(58, 58));
    m_colorList->setGridSize(QSize(76, 72));
    m_colorList->setContextMenuPolicy(Qt::CustomContextMenu);
    right->addWidget(m_colorList, 1);
    auto *buttons = new QHBoxLayout;
    auto *saveCurrent = new QPushButton(QStringLiteral("收藏当前色"), body);
    auto *enterCode = new QPushButton(QStringLiteral("输入色值"), body);
    buttons->addWidget(saveCurrent);
    buttons->addWidget(enterCode);
    buttons->addStretch();
    right->addLayout(buttons);
    columns->addLayout(right, 1);

    connect(newPalette, &QPushButton::clicked, this, [this] { changePaletteName(true); });
    connect(saveCurrent, &QPushButton::clicked, this, &PaletteBook::addCurrentColor);
    connect(enterCode, &QPushButton::clicked, this, &PaletteBook::addByCode);
    m_saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(m_saveShortcut, &QShortcut::activated, this, &PaletteBook::addCurrentColor);
    connect(m_paletteList, &QListWidget::customContextMenuRequested, this, &PaletteBook::paletteMenu);
    connect(m_colorList, &QListWidget::customContextMenuRequested, this, &PaletteBook::colorMenu);
    connect(m_paletteList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0) return;
        m_selected = row;
        m_save();
        refreshColors();
    });
    const auto applyItem = [this](QListWidgetItem *item) {
        m_applyColor(parseHex(item->data(Qt::UserRole).toString()));
    };
    connect(m_colorList, &QListWidget::itemClicked, this, applyItem);
    connect(m_colorList, &QListWidget::itemActivated, this, applyItem);
    refreshPalettes();
}

void PaletteBook::setSaveShortcut(const QKeySequence &key)
{
    m_saveShortcut->setKey(key);
}

void PaletteBook::refreshPalettes()
{
    const QSignalBlocker blocker(m_paletteList);
    m_paletteList->clear();
    for (const auto &palette : m_palettes) {
        auto *item = new QListWidgetItem(palette.name, m_paletteList);
        item->setTextAlignment(Qt::AlignCenter);
        item->setToolTip(palette.name);
    }
    m_paletteList->setCurrentRow(m_selected);
    refreshColors();
}

void PaletteBook::refreshColors()
{
    m_colorList->clear();
    for (const QString &code : m_palettes.at(m_selected).colors) {
        QPixmap swatch(58, 58);
        swatch.fill(Qt::transparent);
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QColor(255, 255, 255, 75));
        painter.setBrush(QColor(code));
        painter.drawEllipse(QRectF(1, 1, 56, 56));
        painter.end();
        auto *item = new QListWidgetItem(QIcon(swatch), QString(), m_colorList);
        item->setData(Qt::UserRole, code);
        item->setData(Qt::AccessibleTextRole, code);
        item->setToolTip(code);
    }
}

void PaletteBook::changePaletteName(bool create)
{
    bool accepted = false;
    const auto name = QInputDialog::getText(this, create ? QStringLiteral("新建分类") : QStringLiteral("重命名分类"),
        QStringLiteral("分类名称"), QLineEdit::Normal, create ? QString() : m_palettes.at(m_selected).name,
        &accepted).trimmed();
    if (!accepted || name.isEmpty()) return;
    const auto sameName = [&name](const Palette &palette) { return palette.name.compare(name, Qt::CaseInsensitive) == 0; };
    if ((create || !sameName(m_palettes.at(m_selected))) &&
        std::any_of(m_palettes.cbegin(), m_palettes.cend(), sameName)) {
        QMessageBox::information(this, windowTitle(), QStringLiteral("这个分类名称已存在。"));
        return;
    }
    if (create) {
        m_palettes.append({name, {}});
        m_selected = m_palettes.size() - 1;
    } else {
        m_palettes[m_selected].name = name;
    }
    m_save();
    refreshPalettes();
}

void PaletteBook::paletteMenu(const QPoint &point)
{
    auto *item = m_paletteList->itemAt(point);
    if (!item) return;
    m_paletteList->setCurrentItem(item);
    QMenu menu(this);
    auto *rename = menu.addAction(QStringLiteral("重命名分类"));
    auto *remove = menu.addAction(QStringLiteral("删除分类"));
    remove->setEnabled(m_palettes.size() > 1);
    auto *action = menu.exec(m_paletteList->viewport()->mapToGlobal(point));
    if (action == rename) changePaletteName(false);
    if (action != remove) return;
    if (!m_palettes.at(m_selected).colors.isEmpty() &&
        QMessageBox::question(this, windowTitle(), QStringLiteral("删除这个分类及其中的颜色？"),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    m_palettes.removeAt(m_selected);
    m_selected = qMin(m_selected, int(m_palettes.size()) - 1);
    m_save();
    refreshPalettes();
}

void PaletteBook::colorMenu(const QPoint &point)
{
    auto *item = m_colorList->itemAt(point);
    if (!item) return;
    const auto code = item->data(Qt::UserRole).toString();
    QMenu menu(this);
    auto *copy = menu.addAction(QStringLiteral("复制 %1").arg(code));
    auto *remove = menu.addAction(QStringLiteral("移除颜色"));
    const auto *action = menu.exec(m_colorList->viewport()->mapToGlobal(point));
    if (action == copy) QApplication::clipboard()->setText(code);
    if (action == remove) {
        m_palettes[m_selected].colors.removeAll(code);
        m_save();
        refreshColors();
    }
}

void PaletteBook::addCurrentColor()
{
    if (!addColor(m_palettes[m_selected], m_currentColor())) return;
    m_save();
    refreshColors();
    m_colorList->scrollToBottom();
}

void PaletteBook::addByCode()
{
    bool accepted = false;
    const auto input = QInputDialog::getText(this, QStringLiteral("添加颜色"), QStringLiteral("输入 HEX 色值"),
        QLineEdit::Normal, hexCode(m_currentColor()), &accepted);
    if (!accepted) return;
    const auto color = parseHex(input.trimmed());
    if (!color.isValid()) {
        QMessageBox::information(this, windowTitle(), QStringLiteral("请输入有效的 HEX 色值，例如 #00AEEF。"));
        return;
    }
    if (!addColor(m_palettes[m_selected], color)) return;
    m_save();
    refreshColors();
    m_colorList->scrollToBottom();
}
