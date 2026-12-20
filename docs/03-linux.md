# 03 · Debian 13, KDE Plasma und Wayland

## L1 · Machbarkeit vor UI-Ausbau prüfen

Sitzungstyp, Plasma-Version, Qt-Plattform, Geräteeigenschaften und verfügbare Desktop-Schnittstellen zur Laufzeit ermitteln. Keine festen event-Nummern. Die folgenden Wege sind zu prüfende Entwicklungsoptionen. Ein funktionierender Shortcut allein belegt weder das Loslassen noch die Unterdrückung der Standardaktion.

### Probe A · Seitentaste

1. Kleines Diagnoseprogramm ohne Mikrofon bauen. Nur das bewusst ausgewählte Zeigegerät beobachten. Ausgabe auf Zeitpunkt, gedrückt, freigegeben und ausgewählte Taste begrenzen. Keine Tastaturprotokolle.
2. Beide Seitentasten der Logitech-Bluetooth-Maus prüfen. BTN_SIDE und BTN_EXTRA sind Kandidaten. Tatsächliche Codes lernen. Andere Geräte mit gleicher Taste ignorieren. Nach Bluetooth-Neuverbindung stabile Zuordnung prüfen. Bei Mehrdeutigkeit Auswahl verlangen.
3. Bevorzugt eine vom Desktop oder einem vorhandenen Remapper unterstützte Zuordnung der Seitentaste zu einer freien Taste wie F13 testen. Globales Shortcut-Portal oder KDE-Integration nur nach Nachweis von Aktivierung und Freigabe verwenden. Konflikte und erforderliche Nutzerfreigaben anzeigen.
4. Falls nötig gerätespezifischen libevdev-Adapter prüfen. Reines Mitlesen unterdrückt die Standardaktion nicht. Ein exklusiver Zugriff betrifft das ganze Gerät. Daher nur mit separatem, eng begrenztem Helfer und geprüftem Weiterleiten aller übrigen Ereignisse über ein virtuelles Zeigegerät erwägen. Eigenes virtuelles Gerät ausschließen. Keine pauschale Freigabe aller Eingabegeräte.
5. Vor einem exklusiven Test zweiten Bedienweg, harte Testfrist und automatisches Freigeben bei Verbindungsverlust sicherstellen. Bei Tod der UI, Pause, Sperre oder verlorenem Heartbeat Zugriff sofort lösen. Kein Griff auf kombinierte Tastaturgeräte. Bei fehlender sicherer Lösung externe Zuordnung und Tastenkürzel anbieten.
6. Im Browser mit vorhandenem Vor- und Zurückverlauf zehnmal halten und lösen. Navigation muss ausbleiben. Klick, Scrollen und Bewegung müssen erhalten bleiben. Nach Pause normale Tastenfunktion prüfen.

Bei Tastenkombination startet die letzte erforderliche Taste. Freigabe eines Bestandteils beendet die Aufnahme. Erst nach Freigabe aller beteiligten Tasten erneut scharf schalten. Wiederholungen ignorieren. Esc nur während aktiver Aufträge beanspruchen. Nicht exklusiv verfügbare Bindungen klar markieren.

### Probe B · Ausgabe ohne Whisper

Mit einem festen Unicode-Testtext in Kate, einem Browser-Textfeld und einem Electron-Editor prüfen. Zuerst über eine vom Nutzer freigegebene Desktop-Schnittstelle einfügen. Alternativ Zwischenablage plus simuliertes Einfügekürzel testen. Qt-Clipboard und bei Bedarf wl-clipboard separat im Hintergrundbetrieb prüfen. Für Tastensimulation Desktop-Portal bevorzugen. uinput nur als gesondert eingerichtete Alternative mit minimalem Funktionsumfang. Kein beliebiger Tastaturbefehl über den Helfer.

- Beim Start Zielreferenz und Änderungszähler erfassen. Vor Ausgabe erneut validieren. Fensteridentität allein erkennt den Wechsel zwischen zwei Feldern im selben Fenster nicht. Prüfen, ob ein Eingabemethoden-Kontext oder eine zugängliche Fokusreferenz das Feld zuverlässig identifiziert. Keine Feldinhalte lesen.
- Bei Fokuswechsel, unbekanntem Ziel, erkannter Passworteingabe, Sperre oder verlorener Freigabe keine automatische Ausgabe. Bei Sperre oder erkanntem Passwort Ergebnis verwerfen. Sonst Ergebnis zur manuellen Übernahme anbieten. Bei Rückkehr zum alten Ziel keine verspätete Automatik.
- Falls die Sitzung kein zuverlässiges Feldsignal bietet, als begrenzten Modus eine bewusst ausgelöste Übernahme per zweiter globaler Taste anbieten. Diesen Modus im Prüfprotokoll getrennt ausweisen. Keine Garantie für beliebige Wayland-Anwendungen geben.
- Modifikatortasten vor Ausgabe freigeben lassen. Nach 1 s abbrechen und Vorschau anbieten. Ziel danach erneut prüfen. Nur Klartext übertragen. Kein Fokuswechsel zur eigenen UI. Kein mehrfaches Einfügen bei unklarem Empfang.
- Strg+V als Standard. Strg+Umschalt+V für ausdrücklich eingerichtete Terminalprofile. In Terminals standardmäßig Vorschau mit manueller Freigabe wegen möglicher Befehlsausführung. Keine automatische Übertragung von Zeilenumbrüchen dorthin.
- Zwischenablage bei aktivierter Wiederherstellung nur für sicher kopierbare Klartextinhalte sichern. Bei komplexen Formaten vorher Vorschau anbieten. Nur wiederherstellen, wenn der Inhalt weiterhin dem eigenen Schreibvorgang gehört und der Abruf ausreichend belegt ist. Ein Timer allein belegt keinen Abruf. Bei Unsicherheit warnen. Neuere Kopien anderer Anwendungen nie überschreiben.
- Bei unbekanntem Ausgang „Einfügen angefordert“ melden. Eine gesendete Tastenkombination beweist keine Übernahme. Zwischen Fokusprüfung und Eingabe kann sich das Ziel ändern. Diese Grenze dokumentieren.

### Quellen für die Implementierung

[Linux-Ereignisse](https://docs.kernel.org/input/event-codes.html) · [uinput](https://docs.kernel.org/input/uinput.html) · [Qt Clipboard](https://doc.qt.io/qt-6/qclipboard.html) · [Debian wl-clipboard](https://packages.debian.org/trixie/wl-clipboard) · [GlobalShortcuts](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.GlobalShortcuts.html)

Verfügbarkeit auf dem Zielgerät separat nachweisen. Nur den tatsächlich getesteten Pfad als unterstützt ausweisen.


### KDE Plasma 6.3.5 – Lebenszyklus globaler Tasten

Bei einem direkt gestarteten Host-Programm ohne vom Portal erkannte Desktop-ID verwendet KDE das Sitzungstoken als Komponentenname. Deswegen besitzt PushToDictate ein festes, anwendungsspezifisches Sitzungstoken für globale Tasten. Request-Tokens bleiben individuell. KDE öffnet bei `BindShortcuts` die Systemsteuerung und antwortet, bevor die Benutzerauswahl abgeschlossen ist. Leere `trigger_description` bedeuten keine gültige Tastenbelegung. Die Anwendung hält die Sitzung offen und aktualisiert die Anzeige über `ShortcutsChanged` und `ListShortcuts`.

Bei der ersten Registrierung unter Plasma 6.3 wird die Sitzung einmal mit dem gleichen Token erneut verbunden, da die Backend-Implementierung die KGlobalAccel-Komponentenreferenz bereits vor der Aktionsregistrierung auflöst. Gespeicherte Zuordnungen können danach bei Neustart oder Fortsetzen ohne erneute Auswahl geladen werden. Globale Aufnahmen benötigen ein vollständiges Druck-/Freigabepaar der tatsächlich zugewiesenen Aktion. Ein gesonderter Tastentest verwendet kein Mikrofon.

Bei Konflikten aus früheren Entwicklungsständen kann der Benutzer die alte PushToDictate-Aktion `token_ptd_…` einmalig in KDE neu zuweisen. Es werden keine KDE-Konfigurationsdateien direkt verändert.

Quellen: [KDE Portal 6.3.5](https://github.com/KDE/xdg-desktop-portal-kde/blob/v6.3.5/src/globalshortcuts.cpp), [KDE-Sitzungsimplementierung](https://github.com/KDE/xdg-desktop-portal-kde/blob/v6.3.5/src/session.cpp), [KDE-Komponentenname](https://github.com/KDE/xdg-desktop-portal-kde/blob/v6.3.5/src/session.h), [XDG GlobalShortcuts](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.GlobalShortcuts.html).


### Automatische Ausgabe und Vorschau

Die Ausgabe startet in der Vorschau. Nach Tastaturfreigabe wird ein einmaliger Unicode-Einfügetest mit der Diktattaste in einem leeren externen Editor angeboten. Er öffnet kein Mikrofon. Erst die ausdrückliche Bestätigung des korrekten Testergebnisses aktiviert den automatischen Modus. Die App prüft die ursprüngliche AT-SPI-Fokusgeneration, das editierbare Zielfeld, Portal-Freigabe und den gemeldeten Modifikatorzustand unmittelbar vor dem Einfügen. Unbekannte, geänderte oder geschützte Ziele bleiben ausgeschlossen; bei unklarer Ausgabe wird nicht automatisch wiederholt. Qt-Clipboard wird bevorzugt; wenn im KDE-Hintergrundbetrieb kein Besitz gemeldet wird, unterstützt der geprüfte Klipper-D-Bus-Pfad das Setzen und den Abgleich ausschließlich mit dem beabsichtigten Text. Eine Clipboard-Wiederherstellung ist weiterhin nicht verfügbar.

Die KDE-Portalversion 6.3.5 unterstützt `NotifyKeyboardKeysym`, und im Zielsystem sind die Methoden `setClipboardContents` und `getClipboardContents` von Klipper vorhanden. Prüfung der Methodenverfügbarkeit ist kein Nachweis der tatsächlichen Einfügung in einem Zielprogramm. Quelle: [KDE RemoteDesktop 6.3.5](https://github.com/KDE/xdg-desktop-portal-kde/blob/v6.3.5/src/remotedesktop.cpp).

#### Desktop-Barrierefreiheit einrichten

Debian 13 mit AT-SPI 2.56.2 meldete `org.a11y.Status.IsEnabled=false` und `ScreenReaderEnabled=false`. Qt 6.8.2 aktiviert die AT-SPI-Anbindung bei mindestens einem dieser Signale oder einem expliziten Startparameter. Ein erfolgreich registrierter AT-SPI-Listener allein bedeutet daher noch keine zugänglichen Zielfelder. Beim Freigeben der Tastatursimulation oder Vorbereiten des Einfügetests prüft die Anwendung den Status und bietet bei deaktivierter Desktop-Barrierefreiheit eine ausdrückliche Zustimmung zur Aktivierung von `IsEnabled` an. Bei Ablehnung bleibt die Vorschau verfügbar. Diese benutzerweite Einstellung kann bestehen bleiben; sie kann auch anderen Anwendungen zugängliche UI-Metadaten verfügbar machen. Bei Bedarf lässt sie sich über `busctl --user set-property org.a11y.Bus /org/a11y/bus org.a11y.Status IsEnabled b false` zurücksetzen, sofern sie zuvor deaktiviert war. Die Bildschirmleser-Einstellung wird nicht geändert. Anschließend den festen Einfügetest in einem leeren Zielfeld wiederholen und nur bei erfolgreicher Übernahme bestätigen. Ein fehlendes Startziel, geänderter Fokus und gedrückte Modifikatoren werden getrennt angezeigt.

Wispr Flow beschreibt Linux-spezifische Eingabeadapter (IBus/Fcitx5 für direkten Text-Commit sowie Clipboard/Paste mit KWin unter KDE). Für PushToDictate bleibt der autorisierte RemoteDesktop-Pfad die erste zu validierende Option; ein Eingabemethoden-Adapter ist eine alternative Entwicklungsrichtung, falls der Feldnachweis oder die Textübernahme weiterhin scheitert. Quellen: [Qt 6.8.2 AT-SPI-Verbindung](https://github.com/qt/qtbase/blob/v6.8.2/src/gui/accessible/linux/dbusconnection.cpp), [Wispr Flow Linux-Integration](https://wisprflow.ai/dictation-blogs/dictation-blogs-linux-speech-to-text).

Für Chromium-basierte Zielanwendungen kann trotz aktivierter Desktop-Barrierefreiheit die Renderer-Struktur fehlen. Der Chromium-Startparameter `--force-renderer-accessibility` bietet einen gezielten Versuch. Für die lokal installierte ChatGPT/Codex-Anwendung lautet der Teststart nach vollständigem Beenden `chatgpt --force-renderer-accessibility`; die Wirksamkeit muss im konkreten Build bestätigt werden. Quelle: [Chromium accessibility technical documentation](https://www.chromium.org/developers/design-documents/accessibility/). Kate wurde nach Desktop-Aktivierung real erfolgreich geprüft. Kitty/Shells sind nach Nutzerentscheidung für die aktuelle Nutzung ausgenommen; der sichere Vorschaumodus bleibt verfügbar.

Der kontrollierte Vergleich unter Brave Origin 1.100.62 mit zwei temporären Browserprofilen bestätigte die Kombination `ACCESSIBILITY_ENABLED=1 brave-origin --force-renderer-accessibility`. Bei einem lokalen Testformular erkannte die Anwendung danach zwei editierbare AT-SPI-Felder und deren Fokuswechsel. Für Codex lautet der entsprechende Versuch `ACCESSIBILITY_ENABLED=1 chatgpt --force-renderer-accessibility`. Die jeweilige Browser-/ChatGPT-Instanz muss vorher vollständig beendet sein; `Opening in existing browser session` bedeutet, dass der neue Start an eine bestehende Instanz weitergereicht wurde und der Parameter daher nicht als wirksam angenommen werden darf. Die Befunde zur tatsächlichen Ausgabe dokumentiert `09-protokoll.md`.

### Zusätzlicher Fcitx5-Adapter

Fcitx5 5.1.12 ist für Debian 13 verfügbar und kann unter KDE Wayland als virtuelle Tastatur vom Compositor gestartet werden. Ein optionales natives Add-on stellt die direkte Textausgabe über den tatsächlichen Fcitx5-Eingabekontext bereit. Die Hauptanwendung verbindet sich nach ausdrücklicher Auswahl des Ausgabewegs mit dem Add-on und verwendet denselben bestätigten Unicode-Einfügetest wie beim Portal. Der Modus wird pro Ausgabeweg erneut bestätigt. Der direkte Commit benötigt weder Zwischenablage noch simulierte Tastendrücke.

Beim Aufnahmestart bezieht die Anwendung eine einmalige, zeitlich begrenzte Referenz für einen fokussierten Kontext mit `SurroundingText`-Fähigkeit oder einer vollständigen D-Bus-IME-Kompositionsfähigkeit (`Preedit`, `FormattedPreedit`, `ClientUnfocusCommit`) eines benannten Programms. Der zweite Weg unterstützt Chromium-/Electron-Clients, die bewusst keinen umgebenden Text übermitteln. Der Adapter liest den umgebenden Text nicht aus. Fcitx-Fokus-, Reset-, Capability-, Cursorrechteck- und Kontextänderungen entziehen die Referenz. Passwort-, sensible, Terminal- und deaktivierte Kontexte sowie Kitty sind ausgeschlossen. Vor dem Commit wird derselbe Kontext erneut geprüft; fehlende oder unklare Rückmeldungen behalten den Vorschaupfad, ohne automatisch auf das Portal zu wechseln oder einen Commit zu wiederholen. Installation und Testverfahren siehe [06-setup.md](06-setup.md).

## Linux desktop coverage

| Environment | Current evidence | Next verification |
|---|---|---|
| Debian 13, Plasma, Wayland | Reference desktop. Live capability probe and isolated portal tests. | Recheck actual recording and insertion after changes. |
| Fedora KDE, Kubuntu, openSUSE Plasma | Shared Plasma adapter and distribution-independent diagnostics. | Native build, Fcitx5 directory, shortcut restore, overlay, Kate and browser insertion on each target. |
| Ubuntu and Fedora GNOME | Simulated composite desktop ID, shortcut lifecycle, GNOME lock signal and portal keyboard capability. | Live portal versions, hold/release, lock, input method and tray availability. |
| Cinnamon, Xfce and other X11 sessions | Generic Qt window, portal discovery and preview fallback. | Native builds and real device tests. No dedicated X11 shortcut or injection backend. |

Distribution names are descriptive. The running session and exposed interfaces
determine available features. The probe reads GlobalShortcuts version and
RemoteDesktop keyboard device support separately. A stopped portal is reported
as unavailable. Recheck after it starts. An advertised capability cannot prove
field continuity or user authorization. An active Fcitx5 service and add-on
still require a verified connection and a successful insertion test.

Build requirements remain Qt 6.8 or later and the common dependencies in the
README. A missing required shared library can prevent launch. Use the shell
diagnostics in that case. No automatic dependency repair is performed.
