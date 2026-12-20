#include "platform/windows/edit.h"
#include "platform/windows/web.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>
#include <cstdio>

namespace {
int fail(const char *reason) {
    std::fprintf(stderr, "::error::Browser fixture: %s\n", reason);
    return 1;
}
} // namespace

// Explicit integration check, never run during ordinary desktop builds.
// Only the disposable browser process may receive the fixed test string.
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 2)
        return fail("expected a browser executable");
    QTemporaryDir root;
    if (!root.isValid())
        return fail("temporary directory unavailable");
    QFile page(root.filePath("fixture.html"));
    if (!page.open(QIODevice::WriteOnly))
        return fail("fixture creation failed");
    page.write(R"HTML(<!doctype html><meta charset="utf-8"><title>PTD waiting</title>
        <label>First<input id="first" autofocus></label>
        <label>Second<input id="second" value="Keep me"></label>
        <label>Password<input type="password" id="secret"></label>
        <script>
        const firstField=document.querySelector('#first');
        const other=document.querySelector('#second');
        const secretField=document.querySelector('#secret');
        setInterval(()=>{
          if(firstField.value==='Grüße' && other.value==='Keep me' && !secretField.value) {
            if(document.title==='PTD ready') {
              other.focus();
              document.title='PTD populated';
              setTimeout(()=>secretField.focus(),3000);
            }
            if(document.activeElement===secretField) document.title='PTD protected';
          } else if(document.activeElement===firstField) document.title='PTD ready';
        },100);
        </script>)HTML");
    page.close();
    QProcess browser;
    browser.setStandardOutputFile(QProcess::nullDevice());
    browser.setStandardErrorFile(QProcess::nullDevice());
    const auto executable = app.arguments().at(1);
    QStringList args{"--user-data-dir=" + root.filePath("profile"),
                     "--no-first-run",
                     "--no-default-browser-check",
                     "--force-renderer-accessibility",
                     "--enable-features=UiaProvider",
                     QUrl::fromLocalFile(page.fileName()).toString()};
    if (QFileInfo(executable).fileName().compare("electron.exe", Qt::CaseInsensitive) == 0) {
        QFile script(root.filePath("main.js"));
        if (!script.open(QIODevice::WriteOnly))
            return fail("Electron fixture creation failed");
        script.write(R"JS(
const {app, BrowserWindow} = require('electron');
const path = require('node:path');
app.setPath('userData', path.join(__dirname, 'profile'));
app.commandLine.appendSwitch('force-renderer-accessibility');
app.commandLine.appendSwitch('enable-features', 'UiaProvider');
let win;
app.whenReady().then(() => {
    win = new BrowserWindow({webPreferences: {sandbox: true, contextIsolation: true, nodeIntegration: false}});
    win.loadFile(path.join(__dirname, 'fixture.html'));
});
app.on('window-all-closed', () => app.quit());
)JS");
        script.close();
        args = QStringList{script.fileName(), "--user-data-dir=" + root.filePath("profile")};
    }
    browser.start(executable, args);
    if (!browser.waitForStarted())
        return fail("browser did not start");
    auto cleanup = qScopeGuard([&] {
        browser.terminate();
        if (!browser.waitForFinished(3000)) {
            browser.kill();
            browser.waitForFinished(3000);
        }
    });
    ptd::windows::NativeEdit backend(true);
    ptd::windows::DirectOutput output(backend);
    if (!output.authorize())
        return fail("focus event registration failed");
    QElapsedTimer timer;
    timer.start();
    bool ready = false, sent = false, populatedRejected = false;
    ptd::windows::WebField last;
    while (timer.elapsed() < 25000) {
        QThread::msleep(150);
        const auto window = GetForegroundWindow();
        DWORD process = 0;
        if (!window || !GetWindowThreadProcessId(window, &process) || process != browser.processId())
            continue;
        wchar_t title[128]{};
        GetWindowTextW(window, title, 128);
        const QString phase = QString::fromWCharArray(title);
        if (!sent && phase.startsWith("PTD ready")) {
            ready = true;
            auto host = backend.focused();
            if (host.process != process || host.window != reinterpret_cast<std::uintptr_t>(window))
                continue;
            const auto target = output.acquire();
            if (target.kind != ptd::FocusKind::Editable) {
                last = ptd::windows::inspectWeb(host);
                continue;
            }
            if (backend.focused() != host)
                return fail("fixture lost focus");
            if (output.commit(target, "Grüße") != ptd::CommitResult::Requested)
                return fail("direct write rejected or not confirmed");
            sent = true;
        } else if (sent && phase.startsWith("PTD populated")) {
            const auto checked = ptd::windows::inspectWeb(backend.focused());
            if (checked.kind() == ptd::FocusKind::Editable)
                return fail("populated field accepted");
            if (checked.writable && !checked.empty && output.acquire().ticket.isEmpty())
                populatedRejected = true;
        } else if (sent && phase.startsWith("PTD protected")) {
            if (!populatedRejected)
                return fail("populated field rejection not verified");
            if (output.acquire().kind == ptd::FocusKind::Protected) {
                std::puts("::notice::Browser fixture verified Unicode insertion and password rejection");
                return 0;
            }
        }
    }
    if (!ready) {
        std::puts("::warning::Browser fixture could not obtain foreground focus. No live browser result.");
        return 77;
    }
    if (!sent)
        std::fprintf(stderr,
                     "::error::Synthetic field flags: edit=%d focused=%d enabled=%d document=%d process=%d "
                     "writable=%d empty=%d id=%d passwordKnown=%d\n",
                     last.edit, last.focused, last.enabled, last.inDocument, last.sameProcess, last.writable,
                     last.empty, !last.runtimeId.isEmpty(), last.password.has_value());
    return fail(sent ? "text or password transition not confirmed" : "no eligible UI Automation field");
}
