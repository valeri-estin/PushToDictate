#include "platform/windows/edit.h"
#include "platform/windows/overlay.h"
#include "platform/windows/web.h"
#include <QApplication>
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
    QApplication app(argc, argv);
    ptd::windows::Overlay overlay(true);
    if (argc != 2)
        return fail("expected a browser executable");
    QTemporaryDir root;
    if (!root.isValid())
        return fail("temporary directory unavailable");
    QFile page(root.filePath("fixture.html"));
    if (!page.open(QIODevice::WriteOnly))
        return fail("fixture creation failed");
    page.write(R"HTML(<!doctype html><meta charset="utf-8"><title>PTD waiting</title>
        <label>First<textarea id="first" autofocus></textarea></label>
        <label>Second<input id="second" value="Keep me"></label>
        <label>Password<input type="password" id="secret"></label>
        <script>
        const firstField=document.querySelector('#first');
        const other=document.querySelector('#second');
        const secretField=document.querySelector('#secret');
        setInterval(()=>{
          if(firstField.value==='' && document.activeElement===firstField) document.title='PTD ready';
          if(firstField.value!=='Grüße' || secretField.value) return;
          if(document.title==='PTD ready' && other.value==='Keep me') {
            // Let UI Automation verify the first value before deliberately moving focus.
            document.title='PTD inserted';
            setTimeout(()=>{
              other.focus();
              other.setSelectionRange(5,5);
              document.title='PTD middle';
            },500);
          }
          if(other.value==='Keep Grüße me' && document.title==='PTD middle') {
            if(other.selectionStart===11 && other.selectionEnd===11) document.title='PTD again';
          }
          if(other.value==='Keep Grüße weiter me' && document.title==='PTD again' &&
             other.selectionStart===18 && other.selectionEnd===18) {
            other.setSelectionRange(0,4);
            document.title='PTD selected';
            setTimeout(()=>secretField.focus(),3000);
          }
          if(document.activeElement===secretField && other.value==='Keep Grüße weiter me')
            document.title='PTD protected';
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
    bool ready = false, sent = false, middle = false, again = false, selectionRejected = false;
    ptd::windows::WebField last;
    // Give each confirmed transition its own deadline, independent of browser startup.
    // Restart only on forward progress so a stuck phase remains bounded.
    bool passwordPhase = false;
    while (timer.elapsed() < 25000) {
        app.processEvents();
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
            overlay.record(.65f, "00:01");
            app.processEvents();
            if (!overlay.visible() || backend.focused() != host)
                return fail("recording overlay lost browser focus");
            overlay.processing();
            app.processEvents();
            if (!overlay.visible() || backend.focused() != host)
                return fail("processing overlay lost browser focus");
            overlay.hide();
            app.processEvents();
            if (backend.focused() != host)
                return fail("hiding the overlay changed the target");
            if (output.commit(target, "Grüße") != ptd::CommitResult::Requested)
                return fail("direct write rejected or not confirmed");
            sent = true;
            timer.restart();
        } else if (sent && ((!middle && phase.startsWith("PTD middle")) ||
                            (middle && !again && phase.startsWith("PTD again")))) {
            const auto host = backend.focused();
            if (host.process != process || host.window != reinterpret_cast<std::uintptr_t>(window))
                continue;
            last = ptd::windows::inspectWeb(host);
            if (last.kind() != ptd::FocusKind::Editable || last.caret.offset != (middle ? 11 : 5))
                continue;
            auto target = output.acquire();
            if (target.kind != ptd::FocusKind::Editable)
                continue;
            if (backend.focused() != host)
                return fail("populated fixture lost focus");
            if (output.commit(target, middle ? "weiter " : "Grüße ") != ptd::CommitResult::Requested)
                return fail("caret insertion rejected");
            timer.restart();
            if (middle)
                again = true;
            else
                middle = true;
        } else if (again && phase.startsWith("PTD selected")) {
            if (!output.acquire().ticket.isEmpty())
                return fail("selection accepted");
            if (!selectionRejected)
                timer.restart();
            selectionRejected = true;
        } else if (again && phase.startsWith("PTD protected")) {
            passwordPhase = true;
            if (!selectionRejected)
                return fail("selection rejection not verified");
            if (output.acquire().kind == ptd::FocusKind::Protected) {
                std::puts("::notice::Verified overlay focus, empty and repeated middle insertion, caret, "
                          "selection and "
                          "password checks");
                return 0;
            }
        }
    }
    if (!ready) {
        std::puts("::warning::Browser fixture could not obtain foreground focus. No live browser result.");
        return 77;
    }
    if (!again)
        std::fprintf(stderr,
                     "::error::Synthetic field flags: edit=%d focused=%d enabled=%d document=%d process=%d "
                     "writable=%d caret=%d id=%d passwordKnown=%d\n",
                     last.edit, last.focused, last.enabled, last.inDocument, last.sameProcess, last.writable,
                     int(last.caret.offset), !last.runtimeId.isEmpty(), last.password.has_value());
    if (!sent)
        return fail("no eligible UI Automation field");
    if (!middle)
        return fail("middle caret not found");
    if (!again)
        return fail("first insertion or caret restoration not confirmed");
    if (!selectionRejected)
        return fail("second insertion or caret restoration not confirmed");
    return fail(passwordPhase ? "password classification not confirmed" : "password focus not reached");
}
