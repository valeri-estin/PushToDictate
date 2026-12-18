# PushToDictate – Implementierungsplan

**Ziel:** Debian 13, KDE Plasma 6, Wayland · **Spezifikation:** 1.1 · **Stand:** 18. Dezember 2026

## 1. Ausgangslage und Ziel

Die bisherige Spezifikation besteht aus sämtlichen 15 Dateien in `docs/`, einschließlich des interaktiven HTML-Mockups. Vor P0 gab es kein eigenständiges Repository und keinen Anwendungscode. Ziel ist eine native, lokal arbeitende Push-to-Talk-Anwendung, die mit einer globalen Tastatur- oder Maustaste ausgelöst wird, Sprache erkennt und das Ergebnis kontrolliert in ein externes Feld überträgt. Die Texteingabe darf niemals einen Auftrag nach Abbruch wiederholen oder eine Nachricht automatisch absenden.

| Funktion | Machbarkeit | Risiko |
|---|---|---|
| Qt Widgets, Tray, lokale Einstellungen | Gut | Niedrig |
| CPU-basierte Whisper-Inferenz | Gut | Niedrig |
| Mehrsprachige Erkennung | Kalibrierung erforderlich | Mittel |
| Globale Tastaturbelegung | Desktop-Integration | Mittel |
| Seitentasten ohne Browsernavigation | Geräte-/Remapper-abhängig | Hoch |
| Automatische Texteingabe | Fokus- und compositorabhängig | Hoch |
| Aktives Aufnahme-Overlay | LayerShellQt-Geräteprüfung | Mittel |
| Modellverwaltung | Gut | Niedrig |

## 2. Zielumgebung und Abhängigkeiten

Die lokale Systemprüfung identifizierte Debian 13.8, Plasma/KWin 6.3.6, Qt 6.8.2, KDE Portal 6.3.5, XDG Desktop Portal 1.20.3, PipeWire 1.4.2, Ryzen 7 PRO 4750U, 29 GiB RAM und x86-64. GlobalShortcuts Version 1 und RemoteDesktop Version 2 antworteten auf lesende D-Bus-Abfragen. Die Anmeldung und Hardwareereignisse sind getrennt zu prüfen.

- C++20, Qt Widgets, Multimedia, D-Bus, Network, SQL und SQLite; CMake/Ninja, CTest, `just`.
- `libsamplerate` für die Konvertierung nach 16-kHz-Float32-Mono.
- whisper.cpp v1.7.6, Git-Commit `a8d002cfd879315632a579e73f0148d06959de36`; CPU als Referenz.
- Optionale AT-SPI- und LayerShellQt-Entwicklungspakete; `libevdev`, `libei`, `wl-clipboard` und Vulkan nur bei belegtem Bedarf.
- Sämtliche Eingaben und Ausgaben über lokale Adapter. Keine Cloud-Erkennung oder Telemetrie.

## 3. Architektur

```mermaid
flowchart TD
  T[Globaler Auslöser] --> C[Diktat-Controller]
  U[Qt Widgets] <--> C
  C --> A[Audioaufnahme]
  A --> R[Resampling]
  R --> W[Whisper-Worker]
  M[Modellverwaltung] --> W
  W --> D[Wörterbuch und Textregeln]
  D --> F[Fokusprüfung]
  F --> O[Ausgabeadapter]
  O --> E[Externes Zielfeld]
  O --> V[Vorschau]
  C --> S[Tray und Overlay]
  C --> H[Optionaler Verlauf]
```

Projektstruktur gemäß `04-architektur.md`: `src/app`, `src/core`, `src/ui`, `src/platform/linux`, `src/audio`, `src/speech`, `src/models`, `src/text`, `src/storage`, `tests`, `tools`, `packaging`. Der Qt-Hauptthread besitzt UI, Controller und Clipboard. Inferenz und Modellwechsel haben einen einzelnen dedizierten Worker. Download arbeitet asynchron. Ein Auftrag besitzt eine eindeutige ID, fixierte Optionen und einen Abbruchstatus. Jede späte Rückgabe wird gegen die ID geprüft. Zustände: Einrichtung, Bereit, Startet, Aufnahme, Verarbeitung, Ausgabe und Pausiert. Abbruch invalidiert die ID vor Aufräumarbeiten. Ein Zeitlimit hält das Ergebnis zur Vorschau zurück und wartet auf die physische Tastenfreigabe.

## 4. Oberfläche

Verbindliche visuelle Referenz ist `reference/Diktat-Mockup.html`. Violett `#6546DA`, aktive Navigation `#EEEAFD`, Hintergrund `#EFF0F6`, Text `#242337`, weiße Karten mit dezenten Rahmen, dunkler violetter Aufnahmebereich, violette/rosa Wellenform, zentrale kapselartige Aufnahmeschaltfläche. Die zehn Seiten Diktat, Verlauf, Modelle, Wörterbuch, Tastenbelegung, Audio, Textausgabe, Allgemein, Datenschutz, Diagnose werden als native Widgets realisiert. Fokusmarkierungen, zugängliche Labels und HiDPI berücksichtigen. Keine WebView-Simulation.

Textliche Vorgaben haben Vorrang bei funktionalen Konflikten. Neuinstallation: Deutsch, kein installiertes Modell, keine Taste, Vorschau, Wörterbuch und Verlauf aus. Echtes Audio, Integritätsprüfung und tatsächliche Systemzustände ersetzen die Simulationen. Ersteinrichtung ermöglicht Modell-, Mikrofon-, Tasten- und externen Einfügetest.

## 5. Globaler Auslöser und Berechtigungen

Zuerst XDG GlobalShortcuts prüfen: Press/Release, Konflikte, Belegungsfreigabe bei Pause, Sperre und Ende. Alternative native KDE-Integration. Falls die Logitech-Seitentaste nicht direkt unterstützt wird, gerätespezifischen externen Remapper auf F13 untersuchen. Einen eigenen libevdev/uinput-Helfer erst nach gesonderter Freigabe und isolierter Geräteprüfung erwägen. Keine Hauptanwendung als root, keine pauschalen Rechte für `/dev/input`, kein exklusiver Zugriff auf kombinierte Tastaturgeräte. Bei Helferbetrieb Fail-open-Freigabe, Heartbeat, Sitzungsprüfung und Weiterleitung aller übrigen Ereignisse testen.

Der Browser darf während der Aufnahme nicht navigieren; Klick, Scrollen und Bewegung bleiben nutzbar. Globales Esc nur nach nachgewiesenen Desktop-Fähigkeiten; lokales Esc und Tray-Abbruch sind immer vorzusehen. Ein fehlendes, nicht exklusives oder nicht vollständig beobachtbares Ereignis wird sichtbar gemeldet.

## 6. Texteingabe

Textziel und Generation des zugänglichen Fokusobjekts beim Auftrag erfassen. Feldwechsel auch im gleichen Fenster erkennen, geschützte Eingaben und Terminals ausschließen, Sitzungsverlust als Abbruch behandeln. AT-SPI und Eingabemethoden-Kontexte untersuchen; RemoteDesktop-Portal als consent-basierte Tastensimulation. Qt Clipboard zuerst, wl-clipboard bei nachgewiesenem Bedarf. Keine generische Tastatur- oder Shell-Schnittstelle. Bei unbestätigtem unverändertem Ziel Ergebnis zurückhalten. Bestätigte zweite globale Aktion bei positiv identifiziertem editierbarem Feld und geklärtem Tastenzustand. Andernfalls manuelles Kopieren. Automatische Ausgabe erst nach gerätespezifischer Validierung, niemals automatisch Enter. Einfügeanforderung ist noch kein bestätigter Empfang. Clipboard-Wiederherstellung nur mit belegtem Eigentum und Abruf; Standard aus.

## 7. Audio, Modelle und Sprachen

Mikrofon nur während bewusstem Diktat/Pegeltest öffnen. Mono-Downmix, zustandsfähige Resampling-Bibliothek, 16 kHz Float32. 150 ms Fehldruck; Stille aussortieren und kurze leise Antworten tatsächlich prüfen. Audio ausschließlich RAM, begrenzte Puffer (120 s Zielpuffer ca. 7,7 MB; 600 s ca. 38,4 MB). Kein Kontext aus vorherigen Diktaten, Übersetzung und Ausgabezeitstempel aus. Abbruch-Callback und ID-Sperre. CPU zuerst, Vulkan nach realer Verifikation.

Ein Sprachcode: fest; mehrere: Wahrscheinlichkeiten aus whisper.cpp, zulässigen Gewinner auswählen und ungekürzte Verteilung auf Plausibilität prüfen. Alle-Modus separat, letzte Auswahl erhalten. Leere Auswahl und inkompatibles Modell sperren. Unsichere Sprache, Gleichstand oder ausgeschlossene dominante Sprache führt zur Vorschau. Diktatwechsel DE, EN, IT, DE offline testen. Gemischtsprachige einzelne Diktate gesondert untersuchen.

Modellkatalog: Tiny, Base, Small, Small Q5_1, Medium, Large v3, Large v3 Turbo; feste HTTPS-Version, Dateigröße, SHA-256, MIT-Lizenzhinweis, Revision. Keine Netzanfrage außer explizitem Bezug. Download in temporäre Datei mit Byte-/Hashprüfung und atomarer Übernahme. Lokaler Import regulärer Dateien aus vertrauenswürdiger Quelle, verwaltete Kopie und isolierte Prüfung. Bestehendes Modell bei erfolglosem Wechsel erhalten. Aktiv und geladen getrennt anzeigen; Warmhalten optional. Kalt-/Warmlauf messen.

## 8. Overlay

Basisversion: dunkle Kapsel mit Status, Dauer, echten Pegelwerten ca. 20–30 Hz bei Aufnahme und Verarbeitung. Leerlauf verborgen. LayerShellQt, LayerOverlay, keine Tastaturinteraktion, leere Eingaberegion, keine reservierte Fläche; gesonderter Prozess bei Bedarf. Klickdurchleitung, Fokus, Mehrmonitor, Skalierung und Sperre real testen. Tray als Fallback. Permanenter Widget-Modus folgt nach Version 1.

## 9. Lokale Daten und Sicherheit

Versionierte JSON-Konfiguration mittels `QSaveFile` (Schema 2), Sicherung bei Migration, unbekannte neuere Konfiguration bewahren. Modellverzeichnis im XDG-Anwendungsprofil. Optionale SQLite-Historie standardmäßig aus, Klartext-Hinweis und Löschung. Audio und zurückgehaltene Ergebnisse nur RAM; Vorschau spätestens nach fünf Minuten, Sperre oder Beenden löschen. Keine Audio-/Text-/Tastatur-/Clipboard-Inhalte in Diagnosen. Modellbezug ist die einzige vorgesehene Netzfunktion. Siehe `security.md` für Vertrauensgrenzen und offene Prüfungen.

Wesentliche Risiken: falsches Ziel, weite Geräteberechtigungen, manipulierte Modelle, doppelte Ausgabe, Aufnahme nach Abbruch, Datenoffenlegung, Ressourcenerschöpfung. Controls und Prüfung direkt an den jeweiligen Schnittstellen; Fehler führen in einen sicheren Modus.

## 10. Phasen und Abnahme

| Phase | Ergebnis und Kriterien |
|---|---|
| P0 | Repository, Build, CTest, Diagnose, `just`, erster echter automatisierter Test; CPU-Build und native Anwendung startfähig. |
| P1 | GlobalShortcuts, Logitech, Fokus und Unicode-Testtext, Portal- und Eingabemethoden-Vergleich, Overlay. T01–T04, T10; reale Integrationsentscheidung pro Zielanwendung. |
| P2 | Zustandsautomat, Auftrags-IDs, Abbruch, Pause, Einzelinstanz, Schema 2, kontrollierte Adapter. T05–T07, T19, T22, T27, T28, T33. |
| P3 | Mikrofon, Resampling, VAD, whisper.cpp, lokales Modell und Testfeld, Mehrsprachigkeit. T08, T09, T11, T12, T29–T32. |
| P4 | Durchgängiges Diktat in mindestens einer externen Anwendung, bestätigte Fokusprüfung, Tray/Overlay und Ausgabeeinrichtung. T01–T12 zusammenspielen. |
| P5 | Modellkatalog, Download, Integrität, Wechsel, Warmhalten, optionaler GPU-Test. T13–T16, T23, T31; zwei Modelle ohne Neustart. |
| P6 | Zehn visuell passende Seiten, Einrichtung, Wörterbuch, Verlauf, Feedback, Autostart und vollständige Einstellungen. T17–T22. |
| P7 | Reproduzierbarer Build, Offline- und 50-Diktate-Dauertest, Installations-/Rückbauanleitung, Sicherheit, vollständige Matrix T01–T33. |
| P8 | Später: dauerhaftes konfigurierbares Widget, Monitor-/Vollbildtests. |

Nach jeder Phase Build, passende Tests und `09-protokoll.md` aktualisieren. Hardwarebelege getrennt von automatisierten Adaptertests führen. Fehlende Hardwarebelege blockieren die Freigabe der betreffenden Funktion.

## 11. Teststrategie und Messungen

Unit: Zustandsübergänge, Abbruch und doppelte Ereignisse; Sprache und Gleichstand; Audioformate und Resampling; Unicode-Wörterbuch; Konfigurationsmigration; Modellintegrität, Downloads, Persistenz, Fokus- und Ausgabestatus. Integration: echte Whisper-Bibliothek, Modellaktivierung, Testfeld, UI, CTest. Hardware: Logitech-Seitentaste, unveränderte Mausfunktion, Unicode-Text genau einmal, Fokuswechsel same-window, Esc, Bluetooth-Verlust, Passwort/Terminal, Overlay ohne Fokus und Klickblockade, DE/EN/IT/DE offline, 50 Diktate. Die vollständigen T01–T33 in `08-tests.md` bleiben verbindlich.

Benchmarks je Modell: ein Kaltstart, zehn warme Durchläufe, Aufnahmebeginn, Modellladezeit, Loslassen bis Ausgabeanforderung, Spitzenspeicher, Wortfehler, kurze und lange Diktate. Grenzwerte erst nach eigener Hardwaremessung entscheiden; keine erfundenen Daten.

## 12. Widersprüche und offene Entscheidungen

- Demo-Defaults unterscheiden sich von Produktvorgaben; Text hat Vorrang. Produktname PushToDictate als Arbeitsannahme (Demo heißt Klang).
- Ungeprüfte Desktop-Fähigkeiten verhindern eine universelle automatische Ausgabe. Nutzer bestätigte explizite Übernahme und externen Remapper vor eigenem Helfer.
- QSettings gegenüber atomarer JSON-Datei: `QSaveFile` gewählt. Eine beschreibbare Konfiguration.
- Dauerhaftes Widget bleibt spätere Option. Aktivitäts-Overlay in V1.
- Unterstützung zunächst Debian 13 KDE Wayland. Zielanwendungen Kate, Browser, Electron; konkrete Produkte noch bestätigen.
- Freigabe für eigenen Eingabehelfer, Latenz-/Qualitätsschwellen, notwendige gemischte Sätze, private Nutzung/Veröffentlichung, Debian-Paket und Quellcodelizenz noch offen.
- VAD-Qualität, konkrete Fokussignale und Clipboard-Abrufnachweis benötigen praktische Messung.

## 13. Arbeitsstand

Die Implementierung wurde nach Freigabe begonnen. Der tatsächliche Test- und Funktionsstand einschließlich offener Anforderungen wird in `09-protokoll.md` geführt. Keine noch nicht geprüfte Plattformfähigkeit gilt kraft dieses Plans als freigegeben.
