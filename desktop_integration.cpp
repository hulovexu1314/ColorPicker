#include "desktop_integration.h"

#include <utility>

#ifdef Q_OS_WIN
#include <QCursor>
#include <QGuiApplication>
#include <QScreen>
#include <QThread>
#include <qt_windows.h>

#include <algorithm>
#include <vector>

namespace {
constexpr wchar_t kWindowClass[] = L"DesktopColorPicker.MessageWindow";
constexpr UINT kActivateMessage = WM_APP + 1;
constexpr UINT kModifiers = MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;
constexpr int kShowBinding = kColorSlotCount * 2 + 1;

struct NativeBinding {
    int id = 0;
    UINT modifiers = 0;
    UINT key = 0;
};

NativeBinding nativeBinding(const QKeySequence &sequence, int id)
{
    if (sequence.count() != 1) return {};
    const auto combination = sequence[0];
    const auto modifiers = combination.keyboardModifiers();
    NativeBinding result{id, 0, 0};
    if (modifiers.testFlag(Qt::ControlModifier)) result.modifiers |= MOD_CONTROL;
    if (modifiers.testFlag(Qt::AltModifier)) result.modifiers |= MOD_ALT;
    if (modifiers.testFlag(Qt::ShiftModifier)) result.modifiers |= MOD_SHIFT;
    if (modifiers.testFlag(Qt::MetaModifier)) result.modifiers |= MOD_WIN;
    if (!(result.modifiers & (MOD_CONTROL | MOD_ALT | MOD_WIN))) return {};

    const int key = combination.key();
    if (key >= Qt::Key_0 && key <= Qt::Key_9 && modifiers.testFlag(Qt::KeypadModifier)) {
        result.key = VK_NUMPAD0 + key - Qt::Key_0;
    } else if ((key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9)) {
        result.key = UINT(key);
    } else if (key >= Qt::Key_F1 && key <= Qt::Key_F24 && key != Qt::Key_F12) {
        result.key = VK_F1 + key - Qt::Key_F1;
    } else if (key >= Qt::Key_Space && key <= Qt::Key_AsciiTilde) {
        const SHORT mapped = VkKeyScanW(wchar_t(key));
        if (mapped == -1) return {};
        result.key = LOBYTE(mapped);
        const BYTE implied = HIBYTE(mapped);
        if (implied & 1) result.modifiers |= MOD_SHIFT;
        if (implied & 2) result.modifiers |= MOD_CONTROL;
        if (implied & 4) result.modifiers |= MOD_ALT;
    }
    return result;
}

QString shortcutLabel(int id)
{
    if (id == kShowBinding) return QStringLiteral("呼出主窗口");
    const int slot = (id - 1) / 2 + 1;
    return id % 2 ? QStringLiteral("颜色槽 %1 的取色键").arg(slot)
                  : QStringLiteral("颜色槽 %1 的粘贴键").arg(slot);
}
} // namespace
#endif

SlotShortcuts defaultSlotShortcuts()
{
    SlotShortcuts result;
    for (int slot = 0; slot < kColorSlotCount; ++slot) {
        const auto key = Qt::Key(Qt::Key_1 + slot);
        result[slot] = {QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::AltModifier, key)),
            QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier, key))};
    }
    return result;
}

struct DesktopIntegration::Impl {
    State state = State::Ready;
    std::function<void()> activate;
    ShortcutHandler shortcut;

#ifdef Q_OS_WIN
    HANDLE mutex = nullptr;
    HWND window = nullptr;
    std::wstring name;
    std::vector<NativeBinding> registered;

    static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE) {
            const auto *creation = reinterpret_cast<const CREATESTRUCTW *>(lParam);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
        }
        auto *self = reinterpret_cast<Impl *>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (self && message == kActivateMessage) {
            if (self->activate) self->activate();
            return 0;
        }
        if (self && message == WM_HOTKEY) {
            const auto binding = std::find_if(self->registered.cbegin(), self->registered.cend(), [&](const auto &item) {
                return item.id == int(wParam) && item.key == HIWORD(lParam) &&
                    item.modifiers == (LOWORD(lParam) & kModifiers);
            });
            if (binding != self->registered.cend()) {
                if (binding->id == kShowBinding) {
                    if (self->activate) self->activate();
                } else if (self->shortcut) {
                    const int index = binding->id - 1;
                    self->shortcut(index / 2, index % 2 ? Operation::Paste : Operation::Pick, int(binding->key));
                }
            }
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }
#endif
};

DesktopIntegration::DesktopIntegration(const QString &instanceName) : m_impl(std::make_unique<Impl>())
{
#ifdef Q_OS_WIN
    m_impl->name = instanceName.toStdWString();
    const std::wstring mutexName = L"Local\\" + m_impl->name;
    m_impl->state = State::Unavailable;
    SetLastError(ERROR_SUCCESS);
    m_impl->mutex = CreateMutexExW(nullptr, mutexName.c_str(), 0, SYNCHRONIZE);
    const auto mutexError = GetLastError();
    if (mutexError == ERROR_ALREADY_EXISTS || (!m_impl->mutex && mutexError == ERROR_ACCESS_DENIED)) {
        m_impl->state = State::AlreadyRunning;
        return;
    }
    if (!m_impl->mutex) return;

    WNDCLASSW windowClass{};
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpfnWndProc = Impl::windowProcedure;
    windowClass.lpszClassName = kWindowClass;
    if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
    m_impl->window = CreateWindowExW(0, kWindowClass, m_impl->name.c_str(), 0, 0, 0, 0, 0,
                                    HWND_MESSAGE, nullptr, windowClass.hInstance, m_impl.get());
    if (m_impl->window) m_impl->state = State::Ready;
#else
    Q_UNUSED(instanceName);
#endif
}

DesktopIntegration::~DesktopIntegration()
{
#ifdef Q_OS_WIN
    clearShortcuts();
    if (m_impl->window) DestroyWindow(m_impl->window);
    if (m_impl->mutex) CloseHandle(m_impl->mutex);
#endif
}

DesktopIntegration::State DesktopIntegration::state() const
{
    return m_impl->state;
}

void DesktopIntegration::requestActivation() const
{
#ifdef Q_OS_WIN
    for (int attempt = 0; attempt < 16; ++attempt) {
        if (const auto window = FindWindowExW(HWND_MESSAGE, nullptr, kWindowClass, m_impl->name.c_str())) {
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            if (pid) AllowSetForegroundWindow(pid);
            PostMessageW(window, kActivateMessage, 0, 0);
            return;
        }
        // The first process can have created the mutex just before its message window.
        QThread::msleep(25);
    }
#endif
}

void DesktopIntegration::setActivationHandler(std::function<void()> handler)
{
    m_impl->activate = std::move(handler);
}

void DesktopIntegration::setShortcutHandler(ShortcutHandler handler)
{
    m_impl->shortcut = std::move(handler);
}

QStringList DesktopIntegration::registerShortcuts(const GlobalShortcuts &shortcuts, bool allowPartial)
{
    QStringList errors;
#ifdef Q_OS_WIN
    clearShortcuts();
    if (!m_impl->window) return {QStringLiteral("无法初始化 Windows 全局快捷键。")};
    std::vector<NativeBinding> requested;
    std::array<QKeySequence, kShowBinding> sequences;
    for (int slot = 0; slot < kColorSlotCount; ++slot) {
        sequences[slot * 2] = shortcuts.colors[slot].pick;
        sequences[slot * 2 + 1] = shortcuts.colors[slot].paste;
    }
    sequences.back() = shortcuts.show;
    for (int id = 1; id <= kShowBinding; ++id) {
        if (sequences[id - 1].isEmpty()) continue;
        const auto name = shortcutLabel(id);
        const auto binding = nativeBinding(sequences[id - 1], id);
        if (!binding.key) {
            errors.append(QStringLiteral("%1无效。请搭配 Ctrl、Alt 或 Windows 键，并使用字母、数字、空格或功能键。").arg(name));
        } else if (binding.modifiers == MOD_CONTROL && binding.key == 'V') {
            errors.append(QStringLiteral("%1不能使用 Ctrl+V。应用需要这个组合键向目标窗口粘贴。").arg(name));
        } else if (std::any_of(requested.cbegin(), requested.cend(), [&binding](const auto &item) {
            return item.key == binding.key && item.modifiers == binding.modifiers;
        })) {
            errors.append(QStringLiteral("%1与另一组快捷键重复。").arg(name));
        } else {
            requested.push_back(binding);
        }
    }
    if (!allowPartial && !errors.isEmpty()) return errors;

    for (const auto &binding : requested) {
        if (RegisterHotKey(m_impl->window, binding.id, binding.modifiers | MOD_NOREPEAT, binding.key)) {
            m_impl->registered.push_back(binding);
        } else {
            errors.append(QStringLiteral("%1（%2）已被占用或由系统保留。")
                              .arg(shortcutLabel(binding.id), sequences[binding.id - 1].toString(QKeySequence::NativeText)));
            if (!allowPartial) {
                clearShortcuts();
                break;
            }
        }
    }
#else
    Q_UNUSED(shortcuts);
    Q_UNUSED(allowPartial);
#endif
    return errors;
}

void DesktopIntegration::clearShortcuts()
{
#ifdef Q_OS_WIN
    for (const auto &binding : m_impl->registered) UnregisterHotKey(m_impl->window, binding.id);
    m_impl->registered.clear();
#endif
}

QColor DesktopIntegration::sampleCursor()
{
#ifdef Q_OS_WIN
    POINT cursor{};
    if (GetPhysicalCursorPos(&cursor)) {
        if (const HDC desktop = GetDC(nullptr)) {
            const COLORREF color = GetPixel(desktop, cursor.x, cursor.y);
            ReleaseDC(nullptr, desktop);
            if (color != CLR_INVALID) return QColor(GetRValue(color), GetGValue(color), GetBValue(color));
        }
    }
    const auto pos = QCursor::pos();
    if (auto *screen = QGuiApplication::screenAt(pos)) {
        const auto local = pos - screen->geometry().topLeft();
        const auto image = screen->grabWindow(0, local.x(), local.y(), 1, 1).toImage();
        if (!image.isNull()) return image.pixelColor(0, 0);
    }
#endif
    return {};
}

DesktopIntegration::WindowId DesktopIntegration::foregroundWindow()
{
#ifdef Q_OS_WIN
    return reinterpret_cast<WindowId>(GetForegroundWindow());
#else
    return 0;
#endif
}

bool DesktopIntegration::shortcutKeysDown(int key)
{
#ifdef Q_OS_WIN
    for (const int held : {VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN, key})
        if (held && GetAsyncKeyState(held) < 0) return true;
#else
    Q_UNUSED(key);
#endif
    return false;
}

bool DesktopIntegration::sendPaste(WindowId target)
{
#ifdef Q_OS_WIN
    if (!target || foregroundWindow() != target || shortcutKeysDown(0)) return false;
    constexpr std::array<WORD, 4> keys{VK_CONTROL, 'V', 'V', VK_CONTROL};
    std::array<INPUT, keys.size()> events{};
    for (size_t i = 0; i < events.size(); ++i) {
        events[i].type = INPUT_KEYBOARD;
        events[i].ki.wVk = keys[i];
        events[i].ki.dwFlags = i >= 2 ? KEYEVENTF_KEYUP : 0;
    }
    const auto sent = SendInput(UINT(events.size()), events.data(), sizeof(INPUT));
    if (sent == events.size()) return true;
    if (sent > 0) SendInput(2, events.data() + 2, sizeof(INPUT));
#else
    Q_UNUSED(target);
#endif
    return false;
}
