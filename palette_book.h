#pragma once

#include <QColor>
#include <QDialog>
#include <QKeySequence>
#include <QList>
#include <QStringList>

#include <functional>

class QListWidget;
class QSettings;
class QShortcut;

struct Palette {
    QString name;
    QStringList colors;
};

class PaletteBook final : public QDialog {
public:
    PaletteBook(QList<Palette> &palettes, int &selected,
                std::function<QColor()> currentColor, std::function<void(QColor)> applyColor,
                std::function<void()> save, QWidget *parent);

    static QList<Palette> load(QSettings &settings);
    static void save(QSettings &settings, const QList<Palette> &palettes);
    static bool addColor(Palette &palette, const QColor &color);
    void refreshColors();
    void setSaveShortcut(const QKeySequence &key);

private:
    void refreshPalettes();
    void changePaletteName(bool create);
    void paletteMenu(const QPoint &point);
    void colorMenu(const QPoint &point);
    void addCurrentColor();
    void addByCode();

    QList<Palette> &m_palettes;
    int &m_selected;
    std::function<QColor()> m_currentColor;
    std::function<void(QColor)> m_applyColor;
    std::function<void()> m_save;
    QListWidget *m_paletteList;
    QListWidget *m_colorList;
    QShortcut *m_saveShortcut = nullptr;
};
