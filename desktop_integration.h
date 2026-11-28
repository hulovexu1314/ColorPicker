#pragma once

#include <QColor>
#include <QKeySequence>
#include <QStringList>

#include <array>
#include <functional>
#include <memory>

constexpr int kColorSlotCount = 3;

struct SlotShortcut {
    QKeySequence pick;
    QKeySequence paste;

    bool operator==(const SlotShortcut &other) const { return pick == other.pick && paste == other.paste; }
};

using SlotShortcuts = std::array<SlotShortcut, kColorSlotCount>;
using SlotColors = std::array<QColor, kColorSlotCount>;

SlotShortcuts defaultSlotShortcuts();

struct GlobalShortcuts {
    SlotShortcuts colors = defaultSlotShortcuts();
    QKeySequence show = QKeySequence(QStringLiteral("Ctrl+Alt+Space"));

    bool operator==(const GlobalShortcuts &other) const { return colors == other.colors && show == other.show; }
};

class DesktopIntegration final {
public:
    enum class State { Ready, AlreadyRunning, Unavailable };
    enum class Operation { Pick, Paste };
    using WindowId = quintptr;
    using ShortcutHandler = std::function<void(int, Operation, int)>;

    explicit DesktopIntegration(const QString &instanceName = QStringLiteral("DesktopColorPicker.904C2C88"));
    ~DesktopIntegration();

    State state() const;
    void requestActivation() const;
    void setActivationHandler(std::function<void()> handler);
    void setShortcutHandler(ShortcutHandler handler);
    QStringList registerShortcuts(const GlobalShortcuts &shortcuts, bool allowPartial = false);
    void clearShortcuts();

    static QColor sampleCursor();
    static WindowId foregroundWindow();
    static bool shortcutKeysDown(int key);
    static bool sendPaste(WindowId target);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
