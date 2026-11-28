#pragma once

#include <QColor>
#include <QDialog>
#include <QHash>
#include <QIcon>
#include <QList>
#include <QStringList>

#include "desktop_integration.h"

class QCheckBox;
class QComboBox;
class QGridLayout;
class QKeySequenceEdit;
class QLabel;
class QListWidget;
class QPushButton;
class QScrollArea;
class QStackedWidget;

struct PickerPreferences {
    QStringList toolOrder;
    QStringList visibleTools;
    bool captionLeft = false;
    int captionStyle = 0;
    bool colorfulCaption = false;
    bool realTime = true;
    GlobalShortcuts shortcuts;
    QHash<QString, QKeySequence> localKeys;
};

struct SettingsTool {
    QString id;
    QString label;
    QIcon icon;
};

struct LocalShortcutOption {
    QString id;
    QString label;
    QKeySequence key;
    QKeySequence defaultKey;
};

class SettingsDialog final : public QDialog {
public:
    SettingsDialog(QList<SettingsTool> tools, const PickerPreferences &current,
                   const QStringList &defaultTools, const QColor &currentColor, QWidget *parent);
    PickerPreferences preferences() const;
    void showShortcutsPage();
    void setShortcutContext(const SlotColors &colors, const QString &status,
                            const QList<LocalShortcutOption> &localKeys,
                            std::function<QString(const PickerPreferences &)> validate);

private:
    QWidget *createToolbarPage();
    QWidget *createAppearancePage(const QColor &currentColor);
    QWidget *createPickerPage();
    QWidget *createShortcutsPage();
    QWidget *createAboutPage(const QIcon &icon);
    void load(const PickerPreferences &preferences);
    void moveTool(int step);

    const QList<SettingsTool> m_tools;
    QStackedWidget *m_pages = nullptr;
    QListWidget *m_toolList = nullptr;
    QComboBox *m_position = nullptr;
    QComboBox *m_style = nullptr;
    QCheckBox *m_colorful = nullptr;
    QCheckBox *m_realTime = nullptr;
    QPushButton *m_shortcutNav = nullptr;
    QLabel *m_shortcutStatus = nullptr;
    QScrollArea *m_shortcutsScroll = nullptr;
    QGridLayout *m_localKeyGrid = nullptr;
    QKeySequenceEdit *m_showKey = nullptr;
    QList<LocalShortcutOption> m_localKeys;
    QHash<QString, QKeySequenceEdit *> m_localEditors;
    QLabel *m_confirmHint = nullptr;
    QLabel *m_cancelHint = nullptr;
    std::array<QKeySequenceEdit *, kColorSlotCount> m_pickKeys{};
    std::array<QKeySequenceEdit *, kColorSlotCount> m_pasteKeys{};
    std::array<QLabel *, kColorSlotCount> m_slotHex{};
    std::array<QWidget *, kColorSlotCount> m_slotSwatches{};
    std::function<QString(const PickerPreferences &)> m_validateShortcuts;
};
