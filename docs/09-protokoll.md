# 09 · Prüfprotokoll

Ausgangsstand ist die Spezifikation. Keine Implementierung oder Geräteprüfung erfolgt. Codex aktualisiert dieses Dokument fortlaufend.

| Paket | Status | Nachweis oder offener Punkt |
|---|---|---|
| P0 | bestanden (Build und Diagnose) | Eigenständiges Repository; nativer CPU-Build, CTest, Systemdiagnose. |
| P1 | teilweise, Geräteprüfung offen | Wayland, zwei Audioeingänge, Tray und Portale nachgewiesen; Taste, Seitentastenunterdrückung, Fokus und Overlay offen. |
| P2 | teilweise | Auftrags-IDs, Abbruch, Timeout, Sprachlogik und Konfigurationsgrundlage automatisiert geprüft; vollständige Adapter-/Gerätetests offen. |
| P3 | teilweise | Qt-Audio, Resampling und native whisper.cpp-Anbindung kompiliert; Testmodellprobe bestanden, echte Diktate offen. |
| P4 | in Entwicklung | Portal-Auslöser und expliziter Einfügepfad implementiert, echte externe Ausgabe noch zu validieren. Automatik gesperrt. |
| P5 | teilweise | Verifizierte Katalogmetadaten, Download-/Import- und Aktivierungspfad implementiert, echte Modelle noch nicht erprobt. |
| P6 | teilweise | Zehn native Seiten, Wörterbuch, Verlauf, Tray, Autostart und Aktivitäts-Overlay vorhanden; offene Anforderungen siehe unten. |
| P7 | teilweise | Separater Release-Build und temporäre Installation geprüft; Geräte-, Offline-, Dauer- und vollständige Sicherheitsabnahme offen. |

## Pro Testlauf ergänzen

- Datum, Commit, Betriebssystem, Plasma, Sitzung, Qt und whisper.cpp-Revision
- Maus, Mikrofon, Backend, Modell-ID und Testanwendung ohne Seriennummern
- Test-ID, Befehl oder Bedienfolge, erwartetes und beobachtetes Verhalten
- Status bestanden, fehlgeschlagen, blockiert oder offen
- Korrektur, Wiederholung und nächster Schritt

## Zielanwendungen

| Anwendung | Druck und Freigabe | Standardaktion unterdrückt | Fokuswechsel erkannt | Einfügen | Freigabemodus |
|---|---|---|---|---|---|
| Kate | offen | offen | offen | offen | offen |
| Browser | offen | offen | offen | offen | offen |
| Electron-Editor | offen | offen | offen | offen | offen |
| Terminal | offen | offen | offen | offen | Vorschau |

## Messwerte

| Modell und Variante | Backend | Audio s | Kaltstart ms | Median ms | Maximum ms | RAM MiB | Wortfehler |
|---|---|---|---|---|---|---|---|
| offen | — | — | — | — | — | — | — |

Keine personenbezogenen Diktate oder Rohdaten einchecken.

Version 1.1 · T27–T33 für die native Anwendung offen. Je Probe erwartete und erkannte Sprache sowie Ausgabemodus dokumentieren. HTML-Simulation separat bewerten.

## Entwicklungsstand 18.12.2026

### Belegte Prüfungen

| Prüfung | Beobachtung |
|---|---|
| `just diagnose` in der Zielsitzung | Debian 13.8, KDE/Wayland, Plasma/KWin 6.3.6, Qt 6.8.2, GlobalShortcuts v1, RemoteDesktop v2. |
| `pushtodictate --probe-environment` | Qt-Plattform `wayland`, zwei Audioeingänge, Tray verfügbar, GlobalShortcuts verfügbar. Mikrofon wurde nicht geöffnet. |
| `just check` | Vollständiger nativer C++20-/Qt-/whisper.cpp-CPU-Build einschließlich optionalem AT-SPI und LayerShellQt sowie fünf CTest-Tests. |
| `just core-test` | Controller-Auftrags-ID, Wiederholung, vorzeitiges Loslassen, Abbruch/späte Ergebnisse, Pause, Geräteverlust, Zeitlimit und Sprachentscheidung. |
| `native_test` | Standardkonfiguration, atomare Speicherung, unbekannte neuere Version, Audio-Resampling 44,1 und 48 kHz, Unicode-/Ganzwortregeln und Ausschluss kaskadierender Ersetzungen. |
| `invalid_model_probe` | Ungültige Modell-Datei im separaten Prozess mit Fehlerstatus erkannt. |
| `upstream_model_fixture` | Mitgeliefertes kleines Testfixture des fixierten whisper.cpp-Revisionsstands erfolgreich geladen und Inferenzprobe ausgeführt. Dieses Fixture besitzt keine produktive Spracherkennungsqualität. |
| `native_ui_smoke` | Alle Seiten konstruiert; offscreen start- und beendbar. Expliziter Headless-Test vermeidet Hardwareabfragen. |
| Visuelle Prüfung | Diktatseite als native Qt-Aufnahme gerendert und mit Mockup-Gestaltung abgeglichen. Die Seitenstruktur, Violett, Kapselschaltfläche, Wellenform und Navigation sind sichtbar. Weitere reale Zustände offen. |
| Sauberer Build | Separates neues Verzeichnis `/tmp/ptd-clean-build`, Release-Konfiguration, 5/5 CTests bestanden. |
| Installation | `cmake --install ... --component app` in einem temporären Verzeichnis erzeugte genau die Binärdatei und Desktop-Datei. Keine fehlenden dynamischen Bibliotheken in `ldd`. |

Die Entwicklungsabhängigkeiten waren systemweit nicht installiert. `sudo` ist in der Agentenumgebung aufgrund `no_new_privs` nicht verfügbar. Debian-Pakete wurden deshalb ausschließlich in `/tmp/ptd-sysroot` entpackt, whisper.cpp v1.7.6 wurde anhand von Commit `a8d002cfd879315632a579e73f0148d06959de36` geprüft und im temporären Verzeichnis gebaut. Es wurden keine Systemberechtigungen geändert, keine Eingabegriffe installiert, keine realen Modellgewichte heruntergeladen und keine Diktate aufgezeichnet. Die Cache-/Build-Pfade sind lokale Verifikationsartefakte, der normale Systempaket-Build ist in der Projekt-README beschrieben.

### Noch nicht geprüfte bzw. nicht vollständige Anforderungen

- T01–T04, T06–T07, T09–T13, T16–T17, T19, T21, T23–T26, T30–T32 benötigen Geräteevidenz. Die vorhandenen Kern- und nativen Tests bilden nur Teilfälle der übrigen Matrix ab; insbesondere T14, T15, T20, T22 und T27–T33 sind noch nicht vollständig automatisiert.
- Portal-Registrierung und physische Press-/Release-Paare, gerätespezifisches Remapping, Browsernavigation, Bluetooth und globales Esc. Esc ist momentan lokal plus Tray-Abbruch verfügbar. Bei Pause, Sperr- oder Portalverlust werden Sitzungen geschlossen. Die tatsächliche Effektivität ist auf dem Gerät zu prüfen.
- Automatische Ausgabe bleibt deaktiviert. Zweite globale Aktion erfordert ein explizit freigegebenes RemoteDesktop-Portal, ein positiv geprüftes editierbares AT-SPI-Fokusobjekt und keinen gemeldeten Modifikator. Die Fokus-/Modifikatorprüfung, Clipboard-Zugriff im Hintergrund und der tatsächliche Empfang sind je Anwendung offen. Ohne diese Bedingungen bleibt die Vorschau/manuelle Kopie verfügbar. Clipboard-Wiederherstellung und weitere Ausgabeprofile sind noch ausstehend.
- Echte Transkription DE/EN/IT, Modellwechsel zwischen zwei realen Modellen, Qualitäts- und Latenzbenchmarks, VAD-Kalibrierung, Ressourcen-/GPU-Prüfung, Download-Fehler- und Wiederholungsprüfungen. Die Spracherkennungswahrscheinlichkeiten verwenden konservative vorläufige Schwellen, kein kalibrierter Nachweis.
- GUI-Basis aller Seiten, Wörterbuchregeln einschließlich Case-Sensitivity, optionaler Verlauf, Autostart und pegelbasiertes separates Overlay vorhanden. Noch ausstehend sind vollständige Ersteinrichtungs-Checkliste, Anwendungs-/Abbrechen-Verhalten aller Einstellungsgruppen, permanente Wiederherstellung bestätigter globaler Belegung, Klanglautstärke, Modellnamen importierter Modelle, vollständige Tray-Modellauswahl, erweiterte Verlaufsfunktionen, Overlay-Position/Monitoreinstellung und KDE-Fokus-/Klickabnahme.
- Release-Freigabe P7 setzt die vollständige T01–T33-Matrix, Dauertest und reale Offline-Prüfung voraus. P8 bleibt spätere Option.

### Nächste reale Prüfung

1. Die gebaute Anwendung `./build/pushtodictate` aus dem Projektordner unter der normalen KDE-Sitzung starten.
2. In Audio den gewünschten Eingang auswählen und den Pegeltest starten. In Modelle ein vertrauenswürdiges Modell lokal importieren oder ausdrücklich zum Download auswählen und aktivieren.
3. Erst intern diktieren; danach die globale Tastaturtaste im Portal freigeben, zehn Druck-/Freigabezyklen mit normaler Mausbedienung prüfen.
4. Feste Unicode-Probe in Kate, Browser und Electron ausführen. Für die explizite zweite globale Aktion Tastatursimulation freigeben und mit F14 bzw. der vom Portal bestätigten Taste in einem leeren Testfeld prüfen. Geschützte Felder, Feldwechsel und Terminal in kontrollierter Umgebung testen.
5. Falls Seitentaste nicht direkt funktioniert, gerätespezifische Zuordnung F13 in einem bewusst eingerichteten Remapper untersuchen. Debian bietet `input-remapper` und `input-remapper-gtk` 2.1.1; kein Remapper wurde installiert oder konfiguriert.
6. Overlay-Vorschau ohne Mikrofon prüfen und erst danach reale Aufnahme- und Klicktests durchführen. Resultate in die obigen Tabellen eintragen.


### Nachbesserung der Modellseite und KDE-Darstellung (18.12.2026)

- Leerer Modellbestand wird ausdrücklich angezeigt. Auswahl und Aktivieren sind deaktiviert, ein direkter Small-Download wird angeboten. Nach Download/Import wird der Kandidat ausgewählt, die Aktivierung bleibt bewusst. Der Fortschrittsbalken samt Abbruchaktion erscheint ausschließlich während eines Downloads; Bytes und Prozent sind separat lesbar.
- Die Anwendung verwendet eine vollständige helle Qt-Farbpalette gemäß HTML-Referenz und den Fusion-Widgetstil. Damit übernehmen Dialoge und Eingabekomponenten keine dunklen Breeze-Farben mit inkompatiblem Text. Deutsche Qt-Standardübersetzungen werden geladen, sofern installiert.
- Der Headless-Smoke-Test setzt absichtlich zuerst eine dunkle Palette und prüft dann die Dialogfarben, leeren Modellbestand und einen vorhandenen lokalen Testkandidaten. Eine erneute echte Sichtprüfung im KDE-Desktop nach Neustart bleibt offen. Kein Modell wurde automatisch heruntergeladen.


### Nachbesserung der globalen Tastenbelegung (18.12.2026)

- Anhand der bestehenden KDE-Einträge bestätigt: bisherige zufällige Sitzungstokens führten zu mehreren aktiven/gespeicherten Komponenten und Konflikten bei Wiederverwendung einer Taste. Die Portalantwort bedeutete zudem noch keine vom Benutzer zugewiesene Taste.
- Stabiles Sitzungstoken, getrennte Request-Tokens, Auswertung späterer KDE-Zuweisungen, aktueller Tastenstatus, Wiederherstellung und ein Tastentest ohne Audio. Bei erster KDE-6.3-Registrierung einmaliger Wiederverbindungsweg zur neu angelegten Komponente. Eingabe der Taste erfolgt in der KDE-Systemsteuerung; ein technisches Texteingabefeld entfällt. Alte globale Zuweisungen werden ausschließlich durch den Nutzer im KDE-Dialog umgewiesen.
- Integrationstest über einen privaten D-Bus prüft die erste Sitzung, verspätete Zuweisung, Druck-/Freigabepaar, wiederholte Signale, Übernahmetaste und Wiederherstellung mit demselben Sitzungstoken. Der Test benötigt einen privaten D-Bus-Socket und wurde daher außerhalb der eingeschränkten Sandbox ausgeführt. Er berührt keine reale Tastenbelegung. Alle sechs Headless-Tests bestanden; der Portaltest wurde fünfmal erfolgreich wiederholt. Reale KDE-Tasten-/Geräteabnahme bleibt offen.
- Die gemeldeten Qt-Ausgaben zu VDPAU und Noto Sans sind Backend-/Schriftwarnungen; sie belegen keinen Fehler beim Tastendruck oder der lokalen CPU-Inferenz.


### Ausgabe und Folgediktate (18.12.2026)

Reale Nutzerbeobachtung: CapsLock löst das Diktat aus. Aufnahme-Overlay, Loslassen und Transkription funktionieren, das erkannte Ergebnis erschien in der früheren Vorschau unterhalb des sichtbaren Bereichs. Eine offene Vorschau blockierte Folgeaufnahmen. Der Fix zeigt sie unabhängig von Scrollposition, erhält mehrere zurückgehaltene Diktate in einem RAM-Eintrag und lässt neue Aufnahmen zu. Globaltaste im aktiven eigenen Diktatfenster führt in das interne Testfeld. Die Ausgabeseite bietet Vorschau, Nur kopieren und automatische Ausgabe nach erfolgreichem, ausdrücklich bestätigtem Einfügetest, mit originaler Fokusprüfung und KDE-Clipboard-Fallback. Externe Aufnahme und tatsächliches Einfügen im Zielprogramm nach der Änderung bleiben separat zu validieren.

Geprüft: Klipper-DBus-Methoden und RemoteDesktop-Keysym-Methode am Zielsystem lesend bestätigt. Headless UI-Test prüft zwei nacheinander zurückgehaltene Textresultate, sichtbare Vorschau und freigegebenen Aufnahmebutton mit aktiviertem lokalen Fixture. Der isolierte Portaltest prüft die Sequenz Ctrl+V und Freigabegrenzen. Kein echtes Diktat oder Clipboard-Inhalt wurde automatisch aufgezeichnet oder gelesen.

Erneute Nutzerprüfung: CapsLock startet und beendet mehrere aufeinanderfolgende Diktate erfolgreich. Automatische Ausgabe in Codex (Electron) bleibt offen. Der Einfügetest meldet eine nicht bestätigte Fokus-/Tastenprüfung. Eine lesende AT-SPI-Prüfung in der laufenden Wayland-Sitzung erkannte das aktive Codex-Fenster, jedoch kein fokussiertes editierbares Objekt; der angekündigte Renderer-Kindknoten war nicht abrufbar. Die Prüfung erfasste ausschließlich Rollen und Zustände, keine Feldinhalte. Nächster Vergleichstest: leeres Kate-Dokument, danach Codex mit verfügbarer Renderer-Barrierefreiheit erneut prüfen. Die erfolgreiche Diktatwiederholung belegt noch keine externe Textübernahme.

### Desktop-Barrierefreiheit und Eingabefeldprüfung (18.12.2026)

Nutzerprüfung: Der feste Einfügetest scheitert gleichermaßen in Kate und Codex. Lesende D-Bus-Prüfung in KDE bestätigt `IsEnabled=false` und `ScreenReaderEnabled=false` (AT-SPI 2.56.2). Der Quellcode von Qt 6.8.2 bestätigt, dass diese Signale die Einrichtung der Accessibility-Verbindung steuern. Die Textausgabe bietet deshalb bei benutzerseitiger Einrichtung die explizite Aktivierung von `IsEnabled` an; Ablehnung oder Nichterreichbarkeit verhindert eine Änderung. Die Einfügeprüfung unterscheidet fehlendes Startziel, Fokuswechsel und Modifier. Reale Übernahme nach Aktivierung bleibt zu prüfen. Wispr Flow dokumentiert separate Linux-Pfade für IBus/Fcitx5 und KDE/KWin; die bestehende autorisierte RemoteDesktop-Ausgabe wird zuerst weiter geprüft.

Automatisierte Verifikation: nativer CPU-Build, Formatprüfung und sechs von sechs CTest-Tests erfolgreich. Der isolierte Portaltest prüft den deaktivierten Status ohne Schreibzugriff, die bewusste Aktivierung über einen simulierten Dienst, den bestätigten Status und den Dienstausfall ohne automatische Aktivierung. Die lesende Introspektion des realen Dienstes bestätigt die beschreibbare `IsEnabled`-Eigenschaft. Eine Änderung der laufenden Nutzerkonfiguration erfolgte durch diesen Test nicht.

Erneute reale Abnahme nach Aktivierung von `IsEnabled`: Der Nutzer bestätigt erfolgreiche Ausgabe in Kate. Codex und Kitty übernehmen noch keinen Text. AT-SPI meldet nun `IsEnabled=true`; Kate und Codex sind registriert, Kitty nicht. Für Codex ist das Fenster zugänglich, der angekündigte Renderer-Kindknoten aber weiterhin nicht verfügbar. Die installierte ChatGPT/Codex-Linux-Version 26.1201.41126 enthält die Chromium-Option `--force-renderer-accessibility`; der Launcher `chatgpt` reicht Argumente an die Anwendung weiter. Die laufende Anwendung verwendet diese Option nicht. Nächster gezielter Versuch nach vollständigem Beenden von Codex: `chatgpt --force-renderer-accessibility` starten, bisherigen Chat wieder öffnen und den Einfügetest wiederholen. Die Option und ihre Wirkung in Codex sind separat zu prüfen. Der Benutzer hat bestätigt, dass Kitty und Shell-Diktate nicht benötigt werden; sie bleiben im bisherigen Vorschaumodus. Kein Terminalprofil oder KWin-Helfer erforderlich.

### Chromium-Renderer-Vergleich (18.12.2026)

Nutzerbeobachtung: Brave Origin scheitert ebenfalls in der normalen Sitzung. `chatgpt --force-renderer-accessibility` meldete `Opening in existing browser session`; die laufende ChatGPT-Instanz und ihre Prozesse hatten das Flag nicht. Damit ist dieser Startversuch keine Prüfung der Option. Brave Origin 1.100.62 wurde in temporären, getrennten Profilen mit einem leeren lokalen HTML-Formular geprüft. Ein erster Versuch wurde durch den Willkommensdialog verfälscht. Beim kontrollierten Vergleich war das lokale Formular in beiden Durchläufen tatsächlich im DOM fokussiert. Ohne zusätzliche Optionen fehlte sein Dokument im AT-SPI-Baum; mit `ACCESSIBILITY_ENABLED=1` und `--force-renderer-accessibility` waren zwei editierbare Eingabefelder vorhanden und eines fokussiert. Die unveränderte C++-Klasse `FocusGuard` von PushToDictate erkannte im Test mit aktivierter Renderer-Barrierefreiheit beide fokussierten Felder (Generationen 2 und 4) und verweigerte danach den Button (Generation 6). Alle Testbrowser wurden geschlossen und die temporären Profile entfernt. Normale Nutzerprofile und Feldinhalte wurden nicht verändert oder gelesen. Reale Ausgabe über die Tastatursimulation in Brave und Codex ist noch offen; der nachgewiesene Fokuspfad ermöglicht den gezielten Einfügetest. Die alternative Fcitx5-Integration bleibt eine gesonderte Entscheidung.

### Fcitx5 als zusätzlicher Ausgabeadapter (19.12.2026)

Nutzerentscheidung: die direkte Eingabemethoden-Ausgabe zusätzlich zur bereits in Kate bestätigten Portal-Ausgabe umsetzen. Fcitx5 5.1.12 und die Qt-/GTK-Frontends sowie Entwicklungsbibliotheken sind auf dem Zielgerät installiert. Der native Adapter wurde kompiliert und in einer getrennten Fcitx5-Sitzung mit eigenem D-Bus, temporärem Profil und ohne grafische Eingabegeräte geladen. Der Test erzeugt zwei künstliche Eingabekontexte über die echte Fcitx5-D-Bus-Frontend-Schnittstelle. Der Protokolltest meldet zuerst die unterstützten Capability-Bits; ohne diese Anmeldung maskierte Fcitx5 moderne Bits und der erste Test war nicht repräsentativ.

Nach Korrektur erfolgreicher direkter Unicode-Commit genau einmal. Wiederholung, Fokuswechsel, Reset, Cursorrechteck-/Textkontextänderung, Passwort, Sensitive, Terminal, deaktivierte bzw. unbekannte Kontexte, Abbruch, zerstörter Kontext und ein fremder D-Bus-Sender werden zurückgewiesen. Änderungen eines inaktiven anderen Eingabekontexts entziehen die gültige Referenz nicht. Beenden des isolierten Fcitx5-Daemons zieht die Client-Freigabe zurück. Es wurden keine Nutzertexte oder echten Eingabefelder für diese automatisierten Tests gelesen oder geändert. Die Plugin-Installation erfordert einmalig Administratorrechte, die Agentenumgebung verweigert `sudo` konkret durch `no new privileges`. Die Systeminstallation und Auswahl in KDE sowie reale direkte Diktate in Kate, Brave und Codex sind gesondert abzunehmen.

Finaler nativer Build, alle sieben CTest-Tests und Formatprüfung erfolgreich. Die Systeminstallation des Add-ons durch den Benutzer wurde lesend verifiziert; Bibliothek und Beschreibung stimmen bytegenau mit dem finalen Build überein. Der Fcitx5-Eingabemethodenprozess war zum Prüfzeitpunkt noch nicht gestartet. Reale Ausgabe nach Auswahl in KDE bleibt offen.

Nutzer hat das Add-on installiert und Fcitx 5 als virtuelle Tastatur gewählt. In der realen KDE-Wayland-Sitzung sind der Fcitx5-Dienst und das PushToDictate-Add-on erreichbar und besitzen dieselbe Prozess-ID. Die reine Kontextdiagnose erkannte für die fokussierte ChatGPT/Codex-Anwendung den D-Bus-Frontend-Kontext mit Capability-Maske `0x6000000032` (Preedit, FormattedPreedit und ClientUnfocusCommit, jedoch ohne SurroundingText). Chromium dokumentiert die effektive IME-Fokusaktualisierung und den Reset beim Wechsel des Textclients; sein GTK-Frontend implementiert keine Übertragung des umgebenden Textes. Der Adapter akzeptiert daher zusätzlich die vollständige Kompositionsfähigkeit bei einem benannten, fokussierten D-Bus-Eingabekontext und hält die ursprünglichen Ausschluss- sowie Einmaligkeitsprüfungen aufrecht. Kitty wird auch anhand seiner Programmkennung ausgeschlossen. Der isolierte Test bestätigt einen zweiten korrekten Unicode-Commit unter dieser Fähigkeitskombination und verweigert unvollständiges Preedit sowie Passwort- und Kitty-Kontexte. Ein isoliertes Brave-Fenster erhielt in der laufenden Sitzung keinen tatsächlichen Desktopfokus; daraus lässt sich keine Aussage zur realen Übernahme ableiten. Alle sieben automatisierten Tests bestehen. Die aktualisierte Systembibliothek muss nach der Installation durch einen erneuten Fcitx5-Start geladen werden. Reale direkte Ausgabe in Brave und Codex ist noch offen. Quellen: [Chromium Linux IME](https://chromium.googlesource.com/chromium/src/+/HEAD/ui/base/ime/linux/input_method_auralinux.cc) und [Chromium GTK IME](https://chromium.googlesource.com/chromium/src/+/refs/tags/127.0.6518.0/ui/gtk/input_method_context_impl_gtk.cc).

### Erneuter Nutzerbericht (19.12.2026)

Codex und Brave funktionierten weiterhin nicht. Lesende Prüfung des realen Systems ergab, dass die laufende Fcitx5-Instanz erneut gestartet worden war, die installierte Bibliothek aber noch dem Build vor der Chromium-Kompositionskorrektur entsprach. Die SHA-256-Prüfsummen des installierten Moduls und des aktuellen Build-Artefakts unterschieden sich. Die Anwendung hatte anfänglich `preview` mit `portal` gespeichert; nach der expliziten Fcitx5-Verbindung wurde `preview` mit `fcitx` gespeichert und die Client-Verbindung war auf dem D-Bus nachweisbar. Der Fcitx5-Dienst meldet `CanRestart=false`, daher ist die KDE-Umschaltung nach dem Austausch weiterhin erforderlich. Das Installationsrezept prüft jetzt die Gleichheit der installierten Bibliothek mit dem Build und meldet das Ergebnis. Einfügetest mit aktualisiertem, neu geladenem Add-on bleibt offen.

Nutzer bestätigt nach Aktualisierung und Neustart von Fcitx5, dass der feste Einfügetest in Codex und Brave erfolgreich ist. Lesende Prüfung bestätigt die übereinstimmende Systembibliothek und die aktive PushToDictate-Fcitx5-Client-Verbindung. Ein echtes Diktat in Pastebin erschien zunächst im Vorschaufenster; die gespeicherte Ausgabe war zu diesem Zeitpunkt weiterhin `preview` mit `fcitx`. Die ausdrückliche Bestätigung des erfolgreichen Einfügetests und ein erneutes Diktat im Modus `automatic` stehen aus. Damit ist der reale feste Unicode-Commit in beiden Zielanwendungen belegt; die automatische Übernahme eines echten Diktats ist noch separat zu prüfen.

Die abschließende lesende Konfigurationsprüfung zeigte `automatic` mit `fcitx`. Damit ist die automatische Ausgabe ausgewählt; ein Nutzerdiktat mit automatisch übernommener Transkription ist weiterhin separat zu bestätigen.

### Autostart im Hintergrund (19.12.2026)

Die bisher fehlende Einstellung `startHidden` ist unter Allgemein als **Beim Anmelden im Hintergrund starten** verfügbar. Der verwaltete Autostart-Eintrag erhält `--autostart`. Nur bei konfiguriertem Modell, globaler Tastenzuweisung und verfügbarem Tray bleibt das Hauptfenster beim Anmelden verborgen; ein manuelles Öffnen bringt es wieder zum Vorschein. Eine zusätzliche Autostart-Instanz signalisiert keinen Fensterwechsel an die laufende Anwendung. Bei bereits bestätigter automatischer Fcitx5-Ausgabe wird der Verbindungsaufbau während des Anwendungsstarts höchstens 15-mal im Sekundenabstand wiederholt. Ein fehlender Dienst führt zur Vorschau; ein deaktivierter automatischer Modus oder Pause beendet die Wiederholungen.

Nativer Build, Formatprüfung und sieben von sieben Tests bestanden. Der Headless-Smoke-Test aktiviert Autostart und Hintergrundstart in einem temporären XDG-Verzeichnis, verifiziert den Startparameter und prüft das Entfernen des eigenen Eintrags sowie den sichtbaren Start ohne erreichbares Tray. Der installierte Fcitx5-Adapter bleibt bytegleich. Die reale Anmeldung in KDE und der versteckte Start im Systembereich sind noch durch einen Nutzerlauf zu prüfen.

### KDE-Anwendungsstarter (19.12.2026)

Ein verwalteter Desktop-Eintrag für den aktuellen Projekt-Build wurde über `just install-launcher` im XDG-Anwendungsverzeichnis des Benutzers installiert. Der KDE-Anwendungscache wurde aktualisiert und der Eintrag über `gio launch` gestartet; der Zielpfad ist ausführbar, eine laufende PushToDictate-Instanz wurde bestätigt. Der Starter verwendet einen absoluten Pfad und benötigt kein Terminal. Die neue Headless-Prüfung deckt Installation, erneute Installation, Entfernung und den Schutz eines fremden Eintrags ab. Alle acht automatisierten Tests bestehen. Anheften an die Taskleiste und Favoriten erfolgt über KDE.

## 2026-12-20 · Interface language

English is the default for new and existing profiles without a recognized
`app.interfaceLanguage`. Only `de` selects German. The General selector saves
through the existing atomic settings writer. Quit and reopen to apply the choice
to the window, tray, Qt dialogs and overlay. The catalog is embedded. No
user-controlled translation file is loaded. Speech settings are independent.

The core tests, launcher and invalid-model checks passed. The isolated offscreen
test verified English → German → English across launches, the Activate button
and unchanged speech settings on each switch. All 284 catalog entries matched
the source strings and placeholders. CMake was unavailable for `just check`.
Changed translation units and resources were rebuilt with temporary Debian Qt
headers and tools and linked with existing unchanged build objects. A clean
build and live KDE tray and Wayland overlay checks remain unverified.

## 2026-12-20 · Platform services regression

Baseline was `92f5a0d`. All eight previous tests passed across the initial
run and a rerun of the two session-bus tests outside the sandbox. The sandbox
prevented isolated session buses from starting. Temporary Debian tools and
development files were extracted outside the repository. The local whisper.cpp
checkout matched the pinned revision. No speech models, system packages,
permissions, remappers or installed add-ons were changed.

| Check | Evidence | Remaining verification |
|---|---|---|
| Shared UI | `just platform-test` passed. No Linux backend in the test build and no direct Qt DBus, AT-SPI, Fcitx5 or LayerShellQt dependency in the ELF dynamic entries. | Native Windows and macOS builds are outside this change. |
| Debian native | Fresh dev configuration with AT-SPI, LayerShellQt and Fcitx5. `just check` passed 9/9. `just core-test` and `just lint` passed. | Other distributions and display servers remain unverified. |
| UI and settings | English and German offscreen initial-window screenshots were byte-identical to the previous executable. All 284 catalog keys match. Smoke tests exercised language switching, model selection, previews and autostart. | Actual login and tray interaction. |
| Triggers and session | Isolated portal test through the native factory verified KDE reattachment, duplicate events, pause/resume, service loss, lock forwarding and managed/foreign autostart entries. | Physical key, live screen lock and reconnect. |
| Output | Simulated focus changes, stale releases, adapter changes, unknown IDs, lost grants and protected targets passed. Native isolated Fcitx5 and fixed portal paste tests passed. | Recheck real Kate, Brave and Codex fields and an automatic spoken dictation. |
| Live KDE | Environment probe reported Wayland, two audio inputs, tray and GlobalShortcuts. Overlay accepted test/hide and exited normally. | Visibility and focus retention during actual recording, microphone quality and model accuracy. |

The saved-adapter test failed before an explicit ID check was added and passed
afterwards. No real audio was recorded or text injected into user applications.
Follow the [device checklist](08-tests.md#desktop-adapter-regression-checks)
before merging into development.

## 2026-12-20 · Linux desktop compatibility, first pass

- The initial simulated Ubuntu GNOME case reproduced KDE-only instructions.
  The two isolated profiles now verify different first-registration behavior,
  desktop-specific lock events and the existing press/release and output flow.
- A missing-service test exposed unintended D-Bus service activation. Explicit
  no-autostart property reads fixed it. The tests also cover disabled AT-SPI,
  pointer-only RemoteDesktop and no grants during discovery. The offscreen
  fake now skips real audio enumeration even on an explicit refresh.
- `just check` passed 10/10. `just platform-test`, `just core-test`,
  `just lint` and the 309-key translation and placeholder check passed. A
  fresh build of the portal tests without LayerShellQt and Fcitx5 development
  integration passed both profiles. The optional module install recipe was
  dry-run only. Debian resolved the existing multiarch location.
- Live Debian 13 KDE Wayland reported two audio inputs, a tray, GlobalShortcuts
  v1, RemoteDesktop v2 with keyboard support, enabled AT-SPI and running Fcitx5
  and add-on services. No user microphone capture, binding or insertion was
  performed. Other distributions still require live checks in the Linux matrix.

## Linux CI container verification

- Local Docker runs passed core checks and all ten headless tests per image
  on Debian 13, Ubuntu 26.04, Fedora 44, Arch Linux and openSUSE Tumbleweed.
  All five registered the expected tests and compiled AT-SPI and LayerShellQt.
- The initial numeric UID lacked a user record, preventing D-Bus startup.
  Added the same container-only account to the running test containers and
  Dockerfile. Verified a fresh Debian image from a Git archive starts a
  private session bus as UID 10001 with all capabilities dropped.
- Shell syntax and actionlint passed. The container runs do not establish
  hardware or live Wayland compatibility.

## Windows x64 preview adapter

- Reproduced the missing hold handler with the new test before implementation.
  The standalone test now passes stale, repeated, released and cancelled holds.
  Formatting and both workflow definitions passed clang-format and actionlint.
- Windows CI requires the native executable and seven headless tests, including
  the real offscreen adapter, model fixture, preview and lock-signal cleanup.
  See the commit checks for the native build result.
- Physical key registration, WTS delivery, microphone, system tray and model
  paths on a live Windows desktop remain unverified. No automatic paste,
  protected-field recognition or installable Windows package is claimed.

## Windows guarded direct output

- The new policy test initially lacked an implementation. Debian now passes
  all 12 headless tests, including mismatched target identity, focus generation
  changes, a newly protected field, stale or revoked tickets and replay.
- Windows CI adds hidden native edit checks for Unicode at the caret, denied
  final validation, password masking, read-only state and a destroyed control.
  No external user window receives test input. See the commit checks for results.
- Real cross-process focus events, UI Automation providers, selection handling
  and live password-field behavior still require the Windows device matrix.

## Windows web field output

- The new field-policy test initially lacked the web adapter. All 13 Debian
  headless tests now pass, including the web policy and virtual identity
  changes on a shared handle. Core, isolated platform, formatting and workflow
  checks passed.
- Windows CI adds an isolated Chrome and Electron fixture with fixed Unicode
  input and a password transition. Inspect the job annotations for verified
  versus skipped desktop checks. Forced accessibility in a disposable profile
  cannot establish ordinary app behavior or Firefox compatibility.

### Chromium empty-field correction

The first live Windows run passed all headless checks but both Chrome and
Electron reported an inconclusive empty-range check on the blank input.
Use the writable ValuePattern's length and require success. The fixture
now also focuses a populated field and requires rejection before advancing
to the password check. Only synthetic field state flags are logged.

## Windows web caret insertion

- Added initially failing caret tests, then verified prefix and suffix
  preservation at the start, middle and end, Unicode boundaries, changed
  values and moved carets. The live fixture requires two middle insertions
  without resetting the caret, selection rejection and password detection.
  See Windows job annotations for the actual desktop result.
- During regression testing the first D-Bus readiness query started a second
  Fcitx5 daemon. The test now checks name ownership before introspection.
  This changes only the test harness.

## Configurable global Windows shortcut

- The initial shortcut test lacked its new implementation. The first Debian
  build exposed outdated portal test calls. After updating them all 13
  headless tests passed, including storage and removal through the shared UI.
- An isolated Qt input probe captured Ctrl+Shift+D. Portable names for the
  supported test cases round-tripped. Formatting, workflow syntax and Windows
  translation placeholders passed.
- Windows CI exercises editor capture, validation, cancel, default, removal,
  native registration conflict and rollback after a simulated save failure.
  See the commit checks for the native result. Physical press/release, AltGr,
  lock and real target application shortcuts remain device checks.

### Windows recording overlay

Debian container verification passed core tests, all 13 headless checks and
the isolated platform contract, including preview and session cleanup. Windows
CI checks native placement, hit testing, focus and destruction, plus the
overlay during guarded browser and Electron output. Physical microphone,
mixed-DPI displays and full-screen behavior still need device verification.

### Windows sign-in and tray

Core tests and all 13 headless Debian checks passed, including the shared
login toggle, visible fallback without a tray and KDE autostart smoke test.
Formatting, Windows and shared window translations, workflow YAML and MSYS2
shell syntax passed locally. Windows CI tests the Run value under a unique
test subkey, including Unicode, conflicting paths, value types and length
limits. The desktop test checks the tray icon, minimize and close preferences
and restoration, or reports a missing tray. See commit checks for native
results. A real Windows sign-out and sign-in remains a device check.

### Portable Windows x64 archive

The packaging tests initially failed because the packager did not exist.
All three policy tests passed after implementation, covering transitive DLLs,
missing and unsafe imports and launch environment isolation. Core tests,
Debian headless tests, formatting and workflow YAML and shell checks passed.
Windows CI builds a fresh ZIP, extracts it to a Unicode path, tests plugins
and the synthetic Whisper fixture and renders the main window on the hosted
runner. Only the ZIP is uploaded. See commit checks for the native result.
A real clean-device test with a microphone and a user-selected model remains open.

The first Windows run stopped before packaging because the Chrome fixture
timed out after its second insertion. Electron passed. Run the ZIP probe before
browser verification and keep upload after all checks. The browser test now
pumps queued events and gives each successful transition a separate bounded
deadline. All focus, caret, selection and password assertions still apply.

### Windows paste-test field detection

The platform contract reproduced stale availability after binding the
shortcut after direct authorization. The corrected contract passes in the
13-test Debian suite. It also checks that unknown and protected targets
show distinct messages without a write or an enabled confirmation button.
Core, archive policy, translations, formatting and workflow syntax passed.
The native CI test exercises an isolated Windows Edit child across processes.
The actual Windows 11 Notepad provider and Brave configuration remain device
checks. Test a new document and Paste-test.html, not the browser address bar.

### Windows shortcut, delivery and tray regressions

An isolated Qt key editor captured Alt+CapsLock. The platform contract failed
when reauthorizing a confirmed adapter reverted to preview. After correction,
core, 13 Debian checks, the isolated contract, archive policy tests, formatting
and translations passed. Windows CI covers Alt+CapsLock capture, saving and
registration, tray icon contrast at three sizes, limited Edit controls,
multiline RichEdit and browser textarea output. Actual Windows 11 Notepad,
Brave/Pastebin, Caps Lock behavior and the taskbar need device verification.

## Windows canvas output

Local core, check (13 tests) and platform contract passed, including grant
persistence, revocation and text validation. Windows CI adds an isolated
cross-process Unicode receiver with stale and revoked grant checks. Actual
WordCraft 0.21.0 delivery and internal focus behavior require Windows 11
verification using the procedure in windows.md.

## Automatic Windows typing and optional exclusions

Replace per-installation grants with case-insensitive executable path exclusions.
The platform test checks cancellation, saving, removal with the app closed and
retention after revoking direct output. The Windows receiver checks default
eligibility, exclusion, stale target rejection after removal and Unicode delivery.
Real WordCraft and internal field changes still require manual verification.
