#include "typing.h"
#include "edit.h"
#include <QDir>
#include <QScopeGuard>
#include <array>
#include <vector>

namespace ptd::windows {
namespace {
struct Application {
    QString path, identity;
};

// winit 0.30 uses this class for native top-level canvas windows.
// Only the focused root can qualify after UI Automation checks.
Application application(HWND window) {
    wchar_t name[128]{};
    if (!window || !IsWindowVisible(window) || !IsWindowEnabled(window) || GetWindow(window, GW_OWNER) ||
        GetAncestor(window, GA_ROOT) != window || !GetClassNameW(window, name, 128) ||
        QString::fromWCharArray(name) != "Window Class")
        return {};
    DWORD pid = 0;
    if (!GetWindowThreadProcessId(window, &pid) || pid == GetCurrentProcessId())
        return {};
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return {};
    auto closeProcess = qScopeGuard([&] { CloseHandle(process); });
    std::array<wchar_t, 32768> buffer{};
    DWORD count = static_cast<DWORD>(buffer.size());
    if (!QueryFullProcessImageNameW(process, 0, buffer.data(), &count))
        return {};
    const auto path = QDir::fromNativeSeparators(QString::fromWCharArray(buffer.data(), count));
    if (path.size() < 4 || path.mid(1, 2) != ":/" || !path.endsWith(".exe", Qt::CaseInsensitive))
        return {};
    // Some terminals also use winit. Never type into known terminal hosts.
    static const QStringList terminals{"alacritty.exe",       "rio.exe",     "wezterm-gui.exe",
                                       "windowsterminal.exe", "conhost.exe", "openconsole.exe",
                                       "mintty.exe",          "kitty.exe"};
    if (terminals.contains(path.section('/', -1), Qt::CaseInsensitive))
        return {};
    const wchar_t root[] = {buffer[0], L':', L'\\', 0};
    if (GetDriveTypeW(root) != DRIVE_FIXED)
        return {};
    HANDLE file = CreateFileW(buffer.data(), FILE_READ_ATTRIBUTES,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    auto closeFile = qScopeGuard([&] { CloseHandle(file); });
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(file, &info) || (!info.nFileIndexHigh && !info.nFileIndexLow))
        return {};
    QString id = QStringLiteral("v1");
    for (DWORD part : {info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow,
                       info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime,
                       info.nFileSizeHigh, info.nFileSizeLow})
        id += "-" + QString::number(part, 16);
    return {path, id};
}

BOOL CALLBACK collect(HWND hwnd, LPARAM data) {
    const auto app = application(hwnd);
    if (!app.identity.isEmpty())
        reinterpret_cast<QStringList *>(data)->append(app.path);
    return TRUE;
}

bool modifiersDown() {
    for (const int key : {VK_SHIFT, VK_CONTROL, VK_MENU, VK_LWIN, VK_RWIN, VK_LBUTTON, VK_RBUTTON})
        if (GetAsyncKeyState(key) & 0x8000)
            return true;
    return false;
}
} // namespace

QStringList NativeEdit::runningApps() const {
    QStringList result;
    if (allowed_)
        EnumWindows(collect, reinterpret_cast<LPARAM>(&result));
    result.removeDuplicates();
    return result;
}

QString eligibleCanvas(const EditTarget &target, const QStringList &exclusions) {
    if (!target.window || target.control != target.window || target.kind != FocusKind::Unknown)
        return {};
    const auto app = application(reinterpret_cast<HWND>(target.window));
    if (app.identity.isEmpty() || exclusions.contains(app.path, Qt::CaseInsensitive))
        return {};
    return app.path + "|" + app.identity;
}

bool typeUnicode(const QString &text, const std::function<bool()> &stillCurrent) {
    const auto printable = typingText(text);
    if (printable.isEmpty())
        return false;
    std::vector<INPUT> batch(printable.size() * 2);
    auto erase = qScopeGuard([&] { SecureZeroMemory(batch.data(), batch.size() * sizeof(INPUT)); });
    size_t i = 0;
    for (QChar ch : printable) {
        INPUT down{};
        down.type = INPUT_KEYBOARD;
        down.ki.wScan = ch.unicode();
        down.ki.dwFlags = KEYEVENTF_UNICODE;
        batch[i++] = down;
        down.ki.dwFlags |= KEYEVENTF_KEYUP;
        batch[i++] = down;
    }
    // WM_HOTKEY release tracks the main key. Allow a short interval for
    // modifier release, then recheck the complete target before one batch.
    for (int attempt = 0; attempt < 20 && modifiersDown(); ++attempt)
        Sleep(10);
    if (modifiersDown() || !stillCurrent() || modifiersDown())
        return false;
    const auto count = static_cast<UINT>(batch.size());
    return SendInput(count, batch.data(), sizeof(INPUT)) == count;
}
} // namespace ptd::windows
