// Include the implementation to exercise the actual widgets and event handlers.
#define main colorPickerApplicationMain
#include "../main.cpp"
#undef main
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEventLoop>
#include <QLabel>
#include <QKeySequenceEdit>
#include <QListWidget>
#include <QPointer>
#include <QScrollArea>
#include <QScrollBar>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QUuid>
#include <iostream>
#include <stdexcept>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <ole2.h>
#endif

static void require(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}

static void waitForEvents(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

static void releaseMouse(QWidget *widget, Qt::MouseButton button, const QPoint &global)
{
    QMouseEvent event(QEvent::MouseButtonRelease, widget->mapFromGlobal(global), global,
                      button, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(widget, &event);
}

static void moveMouse(QWidget *widget, const QPoint &global)
{
    QMouseEvent event(QEvent::MouseMove, widget->mapFromGlobal(global), global,
                      Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(widget, &event);
}

class PaintProbe : public QObject {
public:
    QPoint position;
    bool painted = false;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Paint && static_cast<QPaintEvent *>(event)->region().contains(position))
            painted = true;
        return QObject::eventFilter(watched, event);
    }
};

static void verifyLivePreview()
{
    QWidget parent;
    const QPoint origin = QGuiApplication::primaryScreen()->geometry().topLeft() + QPoint(10, 10);
    const QRect previewRect(176, 55, 72, 72);
    const QColor base("#102030"), changed("#abc123"), covered("#2070ef");
    const QPoint first(35, 145), sameColor(40, 145), different(350, 145), inside(177, 56);
    QImage image(480, 240, QImage::Format_RGB32);
    image.fill(base);
    image.setPixelColor(different, changed);
    image.setPixelColor(inside, covered);
    ScreenPickOverlay overlay({{QRect(origin, image.size()), image}}, [](QColor) {}, &parent);
    overlay.setAttribute(Qt::WA_TransparentForMouseEvents);
    PaintProbe probe;
    probe.position = QPoint(245, 122);
    overlay.installEventFilter(&probe);
    overlay.show();
    moveMouse(&overlay, origin + first);

    QList<QColor> rendered;
    overlay.setLivePreview(previewRect.translated(origin), [&](QColor color) {
        rendered.append(color);
        QPixmap pixmap(previewRect.size());
        pixmap.fill(color);
        return pixmap;
    });
    waitForEvents(50);
    require(probe.painted && rendered == QList<QColor>{base}, "Initial preview was not rendered");

    probe.painted = false;
    moveMouse(&overlay, origin + sameColor);
    waitForEvents(50);
    require(!probe.painted && rendered == QList<QColor>{base}, "Same-color motion invalidated the preview");

    moveMouse(&overlay, origin + different);
    waitForEvents(50);
    require(probe.painted && rendered == QList<QColor>{base, changed}, "Changed color did not refresh the preview");

    probe.painted = false;
    moveMouse(&overlay, origin + inside);
    waitForEvents(50);
    require(probe.painted && rendered == QList<QColor>{base, changed}, "Covered preview did not clear without rendering");
    require(overlay.grab(QRect(probe.position, QSize(1, 1))).toImage().pixelColor(0, 0) == base,
            "Covered preview remained visible outside the lens");

    probe.painted = false;
    moveMouse(&overlay, origin + different);
    waitForEvents(50);
    require(probe.painted && rendered == QList<QColor>{base, changed}, "Revealed preview did not reuse the last render");
    require(overlay.grab(QRect(probe.position, QSize(1, 1))).toImage().pixelColor(0, 0) == changed,
            "Revealed preview did not repaint its saved color");
}

static void typeText(QLineEdit *field, const QString &text)
{
    field->setFocus();
    field->selectAll();
    QKeyEvent key(QEvent::KeyPress, 0, Qt::NoModifier, text);
    QCoreApplication::sendEvent(field, &key);
}

static QAction *windowAction(PickerWindow &window, const QString &name)
{
    for (auto *action : window.actions())
        if (action->text() == name) return action;
    throw std::runtime_error("Window action missing");
}

static void captureWidget(QWidget *widget, const QString &name)
{
    const auto directory = qEnvironmentVariable("COLORPICKER_TEST_RENDER_DIR");
    if (directory.isEmpty()) return;
    require(widget->grab().save(QDir(directory).filePath(name + QStringLiteral(".png"))),
            "Unable to render widget to PNG");
}

static void verifySettings(PickerWindow &window)
{
    auto *settings = windowAction(window, QStringLiteral("设置"));
    bool toolbarUpdated = false;
    bool pagesWorked = false;
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto *tools = dialog->findChild<QListWidget *>(QStringLiteral("toolbarSettings"));
        auto *appearance = dialog->findChild<QPushButton *>(QStringLiteral("settingsNav1"));
        auto *picker = dialog->findChild<QPushButton *>(QStringLiteral("settingsNav2"));
        auto *shortcuts = dialog->findChild<QPushButton *>(QStringLiteral("settingsNav3"));
        auto *about = dialog->findChild<QPushButton *>(QStringLiteral("settingsNav4"));
        auto *position = dialog->findChild<QComboBox *>(QStringLiteral("captionPosition"));
        auto *style = dialog->findChild<QComboBox *>(QStringLiteral("captionStyle"));
        auto *colorful = dialog->findChild<QCheckBox *>(QStringLiteral("captionColorful"));
        auto *realTime = dialog->findChild<QCheckBox *>(QStringLiteral("pickerRealTime"));
        auto *save = dialog->findChild<QPushButton *>(QStringLiteral("savePickerSettings"));
        if (!tools || tools->count() != 8 || !appearance || !picker || !shortcuts || !about ||
            !position || !style || !colorful || !realTime || !save) {
            dialog->reject();
            return;
        }
        const auto clickSwitch = [tools](int row) {
            const auto itemRect = tools->visualItemRect(tools->item(row));
            const QPoint point(itemRect.right() - 31, itemRect.center().y());
            auto *viewport = tools->viewport();
            QMouseEvent press(QEvent::MouseButtonPress, point, viewport->mapToGlobal(point),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(viewport, &press);
            releaseMouse(viewport, Qt::LeftButton, viewport->mapToGlobal(point));
        };
        captureWidget(dialog, QStringLiteral("settings"));
        clickSwitch(0);
        clickSwitch(7);
        const bool switchesWorked = tools->item(0)->checkState() == Qt::Unchecked &&
            tools->item(7)->checkState() == Qt::Checked;
        tools->setCurrentRow(7);
        for (auto *move : dialog->findChildren<QPushButton *>(QStringLiteral("settingsMove"))) {
            if (move->property("moveDirection").toString() == QStringLiteral("up")) move->click();
        }
        toolbarUpdated = switchesWorked && tools->item(6)->data(Qt::UserRole).toString() == QStringLiteral("random");

        appearance->click();
        const bool disabledByDefault = !colorful->isEnabled();
        position->setCurrentIndex(1);
        style->setCurrentIndex(1);
        colorful->click();
        QCoreApplication::processEvents();
        captureWidget(dialog, QStringLiteral("settings-appearance"));
        if (!qEnvironmentVariableIsEmpty("COLORPICKER_TEST_RENDER_DIR")) {
            style->showPopup();
            captureWidget(style->view()->window(), QStringLiteral("settings-dropdown"));
            style->hidePopup();
        }
        const QSize originalSize = dialog->size();
        dialog->resize(620, 430);
        QCoreApplication::processEvents();
        auto *appearanceScroll = dialog->findChild<QScrollArea *>(QStringLiteral("settingsAppearanceScroll"));
        const bool compactScrolls = appearanceScroll && appearanceScroll->verticalScrollBar()->maximum() > 0;
        captureWidget(dialog, QStringLiteral("settings-compact"));
        dialog->resize(originalSize);
        picker->click();
        captureWidget(dialog, QStringLiteral("settings-picker"));
        realTime->click();
        const bool radioWorked = !realTime->isChecked();
        realTime->click();
        shortcuts->click();
        auto *firstPick = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("slotPick1"));
        auto *thirdPaste = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("slotPaste3"));
        auto *showKey = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("shortcutShow"));
        auto *copyHexKey = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("localShortcut_copyHex"));
        const auto defaults = defaultSlotShortcuts();
        const bool shortcutFields = firstPick && firstPick->isVisible() && thirdPaste && thirdPaste->isVisible() &&
            showKey && showKey->keySequence() == GlobalShortcuts().show && copyHexKey &&
            copyHexKey->keySequence() == QKeySequence(QStringLiteral("Ctrl+W")) &&
            firstPick->keySequence() == defaults[0].pick && thirdPaste->keySequence() == defaults[2].paste;
        captureWidget(dialog, QStringLiteral("settings-shortcuts"));
        if (thirdPaste) thirdPaste->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Alt+F9")));
        if (showKey) showKey->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Alt+F10")));
        bool refusedDuplicate = false;
        if (copyHexKey && showKey) {
            copyHexKey->setKeySequence(showKey->keySequence());
            save->click();
            auto *status = dialog->findChild<QLabel *>(QStringLiteral("settingsShortcutStatus"));
            refusedDuplicate = dialog->isVisible() && status && status->isVisible() &&
                status->text().contains(QStringLiteral("相同"));
            copyHexKey->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Shift+H")));
        }
        about->click();
        captureWidget(dialog, QStringLiteral("settings-about"));
        const auto *author = dialog->findChild<QLabel *>(QStringLiteral("settingsAuthor"));
        pagesWorked = disabledByDefault && colorful->isEnabled() && colorful->isChecked() &&
            compactScrolls && shortcutFields && refusedDuplicate &&
            radioWorked && about->isChecked() && dialog->findChild<QPushButton *>(QStringLiteral("settingsReference")) &&
            author && author->isVisible() && author->text() == QStringLiteral("淡水千痕") &&
            dialog->windowIcon().cacheKey() == window.windowIcon().cacheKey();
        save->click();
    });
    settings->trigger();
    require(toolbarUpdated && pagesWorked, "Settings controls did not apply visibility, order or appearance");
    require(window.findChild<QPushButton *>(QStringLiteral("pinTool"))->isHidden() &&
            window.findChild<QPushButton *>(QStringLiteral("randomTool"))->isVisible(),
            "Settings did not reconfigure the toolbar");
    require(windowAction(window, QStringLiteral("复制 HEX 色值"))->shortcut() == QKeySequence(QStringLiteral("Ctrl+Shift+H")),
            "New local shortcut did not reach the command");

    bool defaultsRestored = false;
    QTimer::singleShot(0, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto *restore = dialog->findChild<QPushButton *>(QStringLiteral("restorePickerSettings"));
        auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("cancelPickerSettings"));
        auto *tools = dialog->findChild<QListWidget *>(QStringLiteral("toolbarSettings"));
        auto *style = dialog->findChild<QComboBox *>(QStringLiteral("captionStyle"));
        auto *thirdPaste = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("slotPaste3"));
        auto *showKey = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("shortcutShow"));
        auto *copyHexKey = dialog->findChild<QKeySequenceEdit *>(QStringLiteral("localShortcut_copyHex"));
        if (restore && cancel && tools && style && thirdPaste && showKey && copyHexKey) {
            restore->click();
            defaultsRestored = tools->item(0)->checkState() == Qt::Checked &&
                tools->item(7)->checkState() == Qt::Unchecked && style->currentIndex() == 0 &&
                thirdPaste->keySequence() == defaultSlotShortcuts()[2].paste &&
                showKey->keySequence() == GlobalShortcuts().show &&
                copyHexKey->keySequence() == QKeySequence(QStringLiteral("Ctrl+W"));
            cancel->click();
        } else {
            dialog->reject();
        }
    });
    settings->trigger();
    require(defaultsRestored && window.findChild<QPushButton *>(QStringLiteral("pinTool"))->isHidden(),
            "Restoring defaults or canceling settings changed the committed toolbar unexpectedly");
}

static void verifyDesktopIntegration()
{
#ifdef Q_OS_WIN
    const auto name = QStringLiteral("ColorPickerRegression.") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool activated = false;
    {
        DesktopIntegration first(name);
        require(first.state() == DesktopIntegration::State::Ready, "First instance did not get ownership");
        first.setActivationHandler([&] { activated = true; });
        DesktopIntegration duplicate(name);
        require(duplicate.state() == DesktopIntegration::State::AlreadyRunning, "Duplicate instance got ownership");
        duplicate.requestActivation();
        waitForEvents(40);
        require(activated, "Duplicate instance did not notify the first");

        GlobalShortcuts keys;
        keys.colors = {};
        keys.show = QKeySequence(QStringLiteral("Ctrl+Alt+F8"));
        keys.colors[0].pick = keys.show;
        require(first.registerShortcuts(keys).join(QLatin1Char(' ')).contains(QStringLiteral("重复")),
                "Duplicate shortcut combinations were accepted");
        keys.show = QKeySequence();
        keys.colors[0].pick = QKeySequence(QStringLiteral("F12"));
        require(!first.registerShortcuts(keys).isEmpty(), "An invalid shortcut combination was accepted");
        keys.colors[0].pick = QKeySequence(QStringLiteral("Ctrl+V"));
        require(first.registerShortcuts(keys).join(QLatin1Char(' ')).contains(QStringLiteral("目标窗口")),
                "Registering Ctrl+V would intercept the program's paste command");
    }
    DesktopIntegration restarted(name);
    require(restarted.state() == DesktopIntegration::State::Ready, "Instance could not be restarted after exit");
#endif
}

#ifdef Q_OS_WIN
class ClipboardBackup {
public:
    ClipboardBackup()
    {
        require(SUCCEEDED(OleInitialize(nullptr)), "Unable to initialize clipboard backup");
        if (FAILED(OleGetClipboard(&m_original))) {
            OleUninitialize();
            throw std::runtime_error("Unable to back up the clipboard");
        }
    }

    ~ClipboardBackup()
    {
        OleSetClipboard(m_original);
        if (m_original) {
            OleFlushClipboard();
            m_original->Release();
        }
        OleUninitialize();
    }

private:
    IDataObject *m_original = nullptr;
};

static void sendHotkey(DesktopIntegration::WindowId target, WORD key, bool paste)
{
    require(DesktopIntegration::foregroundWindow() == target, "The test input window lost focus");
    const std::array<WORD, 4> keys{VK_CONTROL, VK_MENU, paste ? WORD(VK_SHIFT) : key, key};
    const size_t count = paste ? 4 : 3;
    std::array<INPUT, 8> input{};
    for (size_t i = 0; i < count * 2; ++i) {
        input[i].type = INPUT_KEYBOARD;
        const bool release = i >= count;
        input[i].ki.wVk = keys[release ? count * 2 - 1 - i : i];
        input[i].ki.dwFlags = release ? KEYEVENTF_KEYUP : 0;
    }
    require(SendInput(UINT(count * 2), input.data(), sizeof(INPUT)) == count * 2,
            "Windows rejected the test hotkey input");
    waitForEvents(200);
}

static void verifyHotkeyWorkflow(QSettings &settings)
{
    const auto initialCursor = QCursor::pos();
    const auto restoreCursor = qScopeGuard([initialCursor] { QCursor::setPos(initialCursor); });
    const std::array<QString, kColorSlotCount> codes{
        QStringLiteral("#2476BD"), QStringLiteral("#D56631"), QStringLiteral("#59A86D")};
    for (int slot = 0; slot < kColorSlotCount; ++slot) {
        const auto key = QStringLiteral("F%1").arg(6 + slot);
        settings.setValue(QStringLiteral("globalShortcuts/pick%1").arg(slot + 1), QStringLiteral("Ctrl+Alt+") + key);
        settings.setValue(QStringLiteral("globalShortcuts/paste%1").arg(slot + 1), QStringLiteral("Ctrl+Alt+Shift+") + key);
    }
    settings.setValue(QStringLiteral("globalShortcuts/show"), QStringLiteral("Ctrl+Alt+F10"));
    settings.sync();

    std::cerr << "Hotkey workflow: opening the isolated input window\n";
    const auto name = QStringLiteral("ColorPickerHotkeyTest.") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    DesktopIntegration desktop(name);
    require(desktop.state() == DesktopIntegration::State::Ready, "Could not start the hotkey test session");
    PickerWindow window(QSettings::IniFormat, &desktop);

    QWidget target(nullptr, Qt::Window | Qt::WindowStaysOnTopHint);
    QVBoxLayout layout(&target);
    std::array<QWidget *, kColorSlotCount> samples{};
    for (size_t i = 0; i < samples.size(); ++i) {
        auto *swatch = new QWidget(&target);
        swatch->setFixedHeight(36);
        swatch->setStyleSheet(QStringLiteral("background:%1").arg(codes[i]));
        layout.addWidget(swatch);
        samples[i] = swatch;
    }
    auto *input = new QLineEdit(&target);
    layout.addWidget(input);
    target.setWindowTitle(QStringLiteral("Picker hotkey regression"));
    target.resize(240, 170);
    target.show();
    target.raise();
    target.activateWindow();
    input->setFocus();
    waitForEvents(160);
    const auto targetId = static_cast<DesktopIntegration::WindowId>(target.winId());
    if (DesktopIntegration::foregroundWindow() != targetId) {
        QCursor::setPos(input->mapToGlobal(input->rect().center()));
        POINT cursor{};
        const auto targetWindow = reinterpret_cast<HWND>(targetId);
        require(GetPhysicalCursorPos(&cursor) && GetAncestor(WindowFromPoint(cursor), GA_ROOT) == targetWindow,
                "The test input is covered by a different window");
        INPUT click[2]{};
        for (auto &event : click) event.type = INPUT_MOUSE;
        click[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        click[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        require(SendInput(2, click, sizeof(INPUT)) == 2, "Could not click the isolated test input window");
        waitForEvents(120);
    }
    require(DesktopIntegration::foregroundWindow() == targetId, "Could not focus the isolated test input window");

    for (size_t slot = 0; slot < samples.size(); ++slot) {
        std::cerr << "Hotkey workflow: picking slot " << slot + 1 << '\n';
        QCursor::setPos(samples[slot]->mapToGlobal(samples[slot]->rect().center()));
        waitForEvents(30);
        sendHotkey(targetId, WORD(VK_F6 + slot), false);
        settings.sync();
        require(settings.value(QStringLiteral("colorSlots/%1").arg(slot + 1)).toString() == codes[slot],
                "Native hotkey did not save the pointed color to its slot");
        require(window.isHidden() && DesktopIntegration::foregroundWindow() == targetId,
                "Background hotkey brought the picker to the foreground");
    }
    ClipboardBackup clipboard;
    for (size_t slot = 0; slot < samples.size(); ++slot) {
        std::cerr << "Hotkey workflow: pasting slot " << slot + 1 << '\n';
        input->clear();
        sendHotkey(targetId, WORD(VK_F6 + slot), true);
        require(input->text() == codes[slot], "Native hotkey did not paste the correct slot into the input");
    }
    std::cerr << "Hotkey workflow: showing the picker\n";
    sendHotkey(targetId, VK_F10, false);
    require(window.isVisible() && DesktopIntegration::foregroundWindow() == window.winId(),
            "Configured global shortcut did not show and activate the picker");
    std::cout << "PASS: Windows hotkeys sampled and pasted three independent colors in the background and showed the picker\n";
}
#endif

static void verifyColorTools(PickerWindow &window)
{
    auto *hex = window.findChild<QLineEdit *>(QStringLiteral("hexValue"));
    auto *red = window.findChild<QLineEdit *>(QStringLiteral("channel0"));
    auto *editor = window.findChild<QWidget *>(QStringLiteral("colorEditor"));
    auto *shadePanel = window.findChild<QWidget *>(QStringLiteral("shadePanel"));
    require(hex && red && editor && shadePanel, "Color editor widgets missing");
    const QIcon initialIcon = window.windowIcon();
    require(!initialIcon.pixmap(QSize(32, 32)).isNull(), "Fixed window icon was not loaded");
    const auto *tray = window.findChild<QSystemTrayIcon *>(QStringLiteral("colorPickerTray"));
    require(window.width() == 440 && window.height() == 150, "Main window is not compact");
    captureWidget(&window, QStringLiteral("main"));

    typeText(hex, QStringLiteral("#345678"));
    require(red->text() == QStringLiteral("52"), "HEX input did not update RGB");
    require(window.windowIcon().cacheKey() == initialIcon.cacheKey(), "Window icon changed with the color");
    if (tray) {
        require(tray->icon().cacheKey() == initialIcon.cacheKey(), "Tray icon differs from the fixed window icon");
        require(tray->toolTip().contains(QStringLiteral("#345678")), "Fixed tray icon stopped updating its color tooltip");
    }
    typeText(red, QStringLiteral("255"));
    require(hex->text() == QStringLiteral("#FF5678"), "RGB input did not update HEX");
    typeText(hex, QStringLiteral("#AB"));
    red->setFocus();
    require(hex->text() == QStringLiteral("#FF5678"), "Invalid HEX did not restore the current color");
    typeText(hex, QStringLiteral("#ABC"));
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QCoreApplication::sendEvent(hex, &enter);
    require(hex->text() == QStringLiteral("#AABBCC"), "Short HEX did not commit via Enter");
    windowAction(window, QStringLiteral("反色"))->trigger();
    require(hex->text() == QStringLiteral("#554433"), "Inverse color is incorrect");
    require(clipboardColor(QStringLiteral("p: #ff0; q: rgb(1, 2, 3)")) == QColor("#ffff00"),
            "The first clipboard color was not selected");
    require(clipboardColor(QStringLiteral("rgb(300, 0, 0); rgb(12 23 34)")) == QColor(12, 23, 34),
            "Clipboard RGB range checking failed");
    require(!clipboardColor(QStringLiteral("#fead43a0 and no valid color")).isValid(),
            "Clipboard parser accepted an incomplete match inside an unsupported value");

    auto *shading = windowAction(window, QStringLiteral("色阶"));
    shading->trigger();
    require(shadePanel->isVisible() && window.height() >= 220, "Shade panel did not expand");
    const auto shades = shadePanel->findChildren<QPushButton *>();
    require(shades.size() == 66, "Expected 22 swatches in each of the three rows");
    const auto expectedShade = shades.first()->toolTip().right(7);
    shades.first()->click();
    require(hex->text() == expectedShade, "Shade click did not apply its color");
    captureWidget(&window, QStringLiteral("shades"));

    auto *focus = windowAction(window, QStringLiteral("专注模式"));
    focus->trigger();
    require(!editor->isVisible() && !shadePanel->isVisible(), "Focus mode hid only part of the editor");
    auto *focusButton = window.findChild<QPushButton *>(QStringLiteral("focusTool"));
    require(focusButton->isVisible(), "Focus mode has no exit button");
    waitForEvents(20);
    for (auto *caption : window.findChildren<QPushButton *>(QStringLiteral("windowCaption")))
        require(!caption->geometry().intersects(focusButton->geometry()), "Focus tool overlaps window controls");
    captureWidget(&window, QStringLiteral("focus"));
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &escape);
    require(editor->isVisible() && shadePanel->isVisible(), "Esc did not restore the editor and shades");
    shading->trigger();
    require(window.height() == 150, "Hiding shades did not restore compact height");

    auto *bookAction = windowAction(window, QStringLiteral("颜色收藏本"));
    bookAction->trigger();
    auto *book = window.findChild<QDialog *>(QStringLiteral("paletteBook"));
    require(book && book->isVisible(), "Colorsbook did not open");
    auto *palettes = book->findChild<QListWidget *>(QStringLiteral("palettes"));
    auto *swatches = book->findChild<QListWidget *>(QStringLiteral("swatches"));
    require(palettes && palettes->count() == 3, "Colorsbook lost its categories");
    require(swatches && swatches->count() == 1, "Legacy favorites were not migrated or deduplicated");
    windowAction(window, QStringLiteral("收藏当前色"))->trigger();
    require(swatches->count() == 2, "Save did not update the active palette");
    bookAction->trigger();
    require(swatches->count() == 2, "Opening Colorsbook saved a duplicate color");
    require(QMetaObject::invokeMethod(swatches, "itemClicked", Qt::DirectConnection,
                                      Q_ARG(QListWidgetItem *, swatches->item(0))),
            "Could not click a Colorsbook item");
    require(hex->text() == QStringLiteral("#123ABC"), "Colorsbook did not apply its selected color");
    palettes->setCurrentRow(1);
    require(swatches->count() == 11, "Preset palette did not load");
    captureWidget(book, QStringLiteral("colorsbook"));
    book->close();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    verifySettings(window);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    try {
        QTemporaryDir settingsDirectory;
        require(settingsDirectory.isValid(), "Unable to isolate test settings");
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ColorPicker"), QStringLiteral("DesktopPicker"));
#ifdef Q_OS_WIN
        if (qEnvironmentVariableIntValue("COLORPICKER_TEST_HOTKEY_IO") == 1) {
            verifyHotkeyWorkflow(settings);
            return 0;
        }
#endif
        settings.setValue(QStringLiteral("favorites"), QByteArray("[\"#123abc\", \"#123ABC\", \"bad value\"]"));
        settings.sync();
        verifyDesktopIntegration();
        verifyLivePreview();

        QWidget parent;
        QImage image(200, 200, QImage::Format_RGB32);
        image.fill(QColor("#102030"));
        image.setPixelColor(100, 60, QColor("#abcdef"));
        const QList<CapturedScreen> screens = {{QRect(-200, -100, 100, 100), image}};
        QColor chosen;
        int calls = 0;
        QPointer<ScreenPickOverlay> overlay = new ScreenPickOverlay(screens, [&](QColor color) {
            chosen = color; ++calls;
        }, &parent);
        releaseMouse(overlay, Qt::LeftButton, QPoint(-150, -70));
        require(chosen == QColor("#abcdef") && calls == 1, "Scaled negative-screen pixel mapping failed");
        releaseMouse(overlay, Qt::RightButton, QPoint(-150, -70));
        require(calls == 1, "Overlay completed more than once");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        require(overlay.isNull(), "Completed overlay was not deleted");

        for (bool keyboard : {false, true}) {
            chosen = QColor("#123456");
            auto *cancel = new ScreenPickOverlay(screens, [&](QColor color) { chosen = color; }, &parent);
            if (keyboard) {
                QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                QCoreApplication::sendEvent(cancel, &escape);
            } else releaseMouse(cancel, Qt::RightButton, QPoint(-150, -70));
            require(!chosen.isValid(), "Cancel must not return a color");
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        }

        PickerWindow window(QSettings::IniFormat);
        window.show();
        waitForEvents(30);
        verifyColorTools(window);
        settings.sync();
        require(settings.value(QStringLiteral("selectedPalette")).toInt() == 1 &&
                PaletteBook::load(settings).at(0).colors.size() == 2,
                "Palette edits did not persist");
        require(settings.value(QStringLiteral("toolbar")).toStringList().contains(QStringLiteral("random")),
                "Toolbar configuration did not persist");
        require(settings.value(QStringLiteral("toolOrder")).toStringList().value(6) == QStringLiteral("random") &&
                settings.value(QStringLiteral("captionLeft")).toBool() &&
                settings.value(QStringLiteral("captionStyle")).toInt() == 1 &&
                settings.value(QStringLiteral("colorfulCaption")).toBool() &&
                settings.value(QStringLiteral("pickerRealTime")).toBool() &&
                settings.value(QStringLiteral("globalShortcuts/paste3")).toString() == QStringLiteral("Ctrl+Alt+F9") &&
                settings.value(QStringLiteral("globalShortcuts/show")).toString() == QStringLiteral("Ctrl+Alt+F10") &&
                settings.value(QStringLiteral("localShortcuts/copyHex")).toString() == QStringLiteral("Ctrl+Shift+H"),
                "Settings changes did not persist after canceling a reset");
        const bool normalQuitBehavior = app.quitOnLastWindowClosed();
        QPushButton *pick = nullptr;
        for (auto *button : window.findChildren<QPushButton *>())
            if (button->toolTip() == QStringLiteral("开始拾色")) pick = button;
        require(pick != nullptr, "Pick toolbar button missing");
        for (int cycle = 0; cycle < 4; ++cycle) {
            auto *hex = window.findChild<QLineEdit *>(QStringLiteral("hexValue"));
            const auto previousColor = hex->text();
            pick->click();
            require(window.isHidden(), "Owner must be hidden before screen capture");
            require(!app.quitOnLastWindowClosed(), "Picking must keep the event loop alive");
            waitForEvents(300);
            ScreenPickOverlay *active = nullptr;
            for (auto *widget : window.findChildren<QWidget *>()) {
                auto *candidate = dynamic_cast<ScreenPickOverlay *>(widget);
                if (candidate && candidate->isVisible()) active = candidate;
            }
            require(active != nullptr, "Visible picking overlay was not created");
            if (cycle % 2 == 0) {
                releaseMouse(active, Qt::LeftButton, QGuiApplication::primaryScreen()->geometry().center());
            } else {
                QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                QCoreApplication::sendEvent(active, &escape);
            }
            waitForEvents(50);
            require(window.isVisible(), "Main window did not return after picking/canceling");
            require(app.quitOnLastWindowClosed() == normalQuitBehavior, "Normal close behavior was not restored");
            if (cycle % 2 != 0) require(hex->text() == previousColor, "Cancel left the preview color active");
            settings.sync();
            require(settings.value(QStringLiteral("lastColor")).toString() == hex->text(),
                    "Picking did not persist the final color");
        }
        if (auto *tray = window.findChild<QSystemTrayIcon *>(QStringLiteral("colorPickerTray"))) {
            require(tray->isVisible() && !tray->icon().isNull(), "Tray icon was not initialized");
            window.close();
            waitForEvents(50);
            require(window.isHidden() && tray->isVisible(), "Close did not keep the tray running");
            require(!app.quitOnLastWindowClosed(), "Tray background mode must keep the app alive");
            tray->contextMenu()->findChild<QAction *>(QStringLiteral("trayShow"))->trigger();
            require(window.isVisible(), "Tray Show did not restore the main window");
            window.close();
            auto *trayMenu = tray->contextMenu();
            trayMenu->popup(QGuiApplication::primaryScreen()->geometry().center());
            trayMenu->setActiveAction(trayMenu->findChild<QAction *>(QStringLiteral("trayPick")));
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QCoreApplication::sendEvent(trayMenu, &enter);
            require(!trayMenu->isVisible(), "Tray menu did not close before picking");
            waitForEvents(300);
            ScreenPickOverlay *active = nullptr;
            for (auto *widget : window.findChildren<QWidget *>()) {
                auto *candidate = dynamic_cast<ScreenPickOverlay *>(widget);
                if (candidate && candidate->isVisible()) active = candidate;
            }
            require(active != nullptr, "Tray Pick did not start background picking");
            releaseMouse(active, Qt::LeftButton, QGuiApplication::primaryScreen()->geometry().center());
            waitForEvents(50);
            require(window.isVisible() && tray->isVisible(), "Background pick did not restore window and tray");
            require(tray->toolTip().contains('#'), "Tray color tooltip was not updated");
            bool exitTimedOut = false;
            QTimer::singleShot(0, tray->contextMenu()->findChild<QAction *>(QStringLiteral("trayExit")), &QAction::trigger);
            QTimer::singleShot(1000, &app, [&] { exitTimedOut = true; app.quit(); });
            app.exec();
            require(!exitTimedOut, "Tray Exit did not exit the event loop");
            std::cout << "PASS: tray close-to-background, show, background pick, exit\n";
        }
        std::cout << "PASS: live preview dirty region, color changes, hide and reveal\n";
        std::cout << "PASS: scaled screen pixel, right-click/Esc cancel, cleanup, four repeated pick/restore cycles\n";
        std::cout << "PASS: color editors, 66 shades, focus mode, clipboard parser, palettes and preferences\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
