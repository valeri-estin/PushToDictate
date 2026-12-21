#include "platform/windows/autostart.h"
#include <QCoreApplication>
#include <QScopeGuard>
#include <QUuid>
#include <cstdio>
#include <qt_windows.h>

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #test);                                \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const auto key =
        (QStringLiteral("Software\\PTD-Test-") + QUuid::createUuid().toString(QUuid::Id128)).toStdWString();
    auto cleanup = qScopeGuard([&] { RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str()); });
    ptd::windows::Autostart login(key, "C:/Meine Geräte/PushToDictate.exe");
    QString error;
    CHECK(!login.enabled() && login.update(false, error));
    CHECK(login.update(true, error) && login.enabled() && login.update(true, error));
    wchar_t buffer[261]{};
    DWORD bytes = sizeof(buffer);
    CHECK(RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"PushToDictate", RRF_RT_REG_SZ, nullptr, buffer,
                       &bytes) == ERROR_SUCCESS);
    CHECK(QString::fromWCharArray(buffer) == "\"C:\\Meine Geräte\\PushToDictate.exe\" --autostart");
    ptd::windows::Autostart other(key, "C:/Other/PushToDictate.exe");
    CHECK(!other.enabled() && !other.update(true, error) && !error.isEmpty());
    CHECK(!other.update(false, error) && login.enabled());
    CHECK(login.update(false, error) && !login.enabled());
    ptd::windows::Autostart longPath(key, "C:/" + QString(260, 'x') + ".exe");
    CHECK(!longPath.update(true, error));
    DWORD foreign = 1;
    CHECK(RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"PushToDictate", REG_DWORD, &foreign,
                          sizeof(foreign)) == ERROR_SUCCESS);
    CHECK(!login.update(true, error) && !login.update(false, error));
    bytes = sizeof(foreign);
    CHECK(RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"PushToDictate", RRF_RT_REG_DWORD, nullptr, &foreign,
                       &bytes) == ERROR_SUCCESS &&
          foreign == 1);
}
