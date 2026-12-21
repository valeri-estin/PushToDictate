#include "autostart.h"
#include <QCoreApplication>
#include <QDir>
#include <QScopeGuard>
#include <algorithm>
#include <array>
#include <qt_windows.h>

namespace ptd::windows {
namespace {
constexpr auto name = L"PushToDictate";
enum class Entry { Missing, Owned, Foreign, Failed };
Entry inspect(HKEY key, const std::wstring &command) {
    std::array<wchar_t, 261> value{};
    DWORD type = 0, bytes = sizeof(value);
    const auto result =
        RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE *>(value.data()), &bytes);
    if (result == ERROR_FILE_NOT_FOUND)
        return Entry::Missing;
    if (result == ERROR_MORE_DATA)
        return Entry::Foreign;
    if (result != ERROR_SUCCESS)
        return Entry::Failed;
    // Compare the entire REG_SZ including its terminator. Reject embedded NULs and extra arguments.
    return type == REG_SZ && bytes == (command.size() + 1) * sizeof(wchar_t) &&
                   std::equal(command.begin(), command.end(), value.begin()) && value[command.size()] == 0
               ? Entry::Owned
               : Entry::Foreign;
}
} // namespace

Autostart::Autostart()
    : Autostart(L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                QCoreApplication::applicationFilePath()) {}
Autostart::Autostart(std::wstring key, const QString &executable)
    : key_(std::move(key)),
      command_(
          (QStringLiteral("\"") + QDir::toNativeSeparators(executable) + "\" --autostart").toStdWString()) {}

bool Autostart::enabled() const {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, key_.c_str(), 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return false;
    auto close = qScopeGuard([&] { RegCloseKey(key); });
    return inspect(key, command_) == Entry::Owned;
}

bool Autostart::update(bool enable, QString &error) {
    error.clear();
    auto fail = [&] {
        error = QObject::tr("Autostart konnte nicht geändert werden.");
        return false;
    };
    if (enable && command_.size() > 260)
        return fail();
    HKEY key = nullptr;
    constexpr REGSAM access = KEY_QUERY_VALUE | KEY_SET_VALUE;
    const auto result = enable ? RegCreateKeyExW(HKEY_CURRENT_USER, key_.c_str(), 0, nullptr,
                                                 REG_OPTION_NON_VOLATILE, access, nullptr, &key, nullptr)
                               : RegOpenKeyExW(HKEY_CURRENT_USER, key_.c_str(), 0, access, &key);
    if (!enable && result == ERROR_FILE_NOT_FOUND)
        return true;
    if (result != ERROR_SUCCESS)
        return fail();
    auto close = qScopeGuard([&] { RegCloseKey(key); });
    const auto entry = inspect(key, command_);
    if (entry == Entry::Foreign) {
        error = QObject::tr("Vorhandener fremder Autostart-Eintrag bleibt erhalten.");
        return false;
    }
    if (entry == Entry::Failed)
        return fail();
    if (enable == (entry == Entry::Owned))
        return true;
    const auto changed =
        enable ? RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE *>(command_.c_str()),
                                static_cast<DWORD>((command_.size() + 1) * sizeof(wchar_t)))
               : RegDeleteValueW(key, name);
    if (changed != ERROR_SUCCESS || inspect(key, command_) != (enable ? Entry::Owned : Entry::Missing))
        return fail();
    return true;
}
} // namespace ptd::windows
