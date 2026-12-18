# 11 · Konzept für später – schwebendes Diktat-Widget

Das vorhandene Aufnahme-Overlay bleibt im Basisumfang. Ein dauerhaft sichtbares, frei konfigurierbares Widget ist eine spätere Option. Die HTML-Referenz zeigt beim Halten eine kompakte Welle innerhalb des Browserfensters. Sie demonstriert keine systemweite Fenstersteuerung.

## Verhalten

- Einstellungen unter Audio → Aufnahme-Overlay. Modi Aus, Nur bei Aktivität und Immer sichtbar. Vorgabe Nur bei Aktivität. Vorschau ohne Mikrofon. Im Leerlauf ausschließlich Statussymbol, Mikrofon geschlossen.
- Kompakte dunkle Kapsel mit Statuspunkt, Wellenform und Zeit. Aufnahme startet mit bestätigtem Eingang. Echte Pegelwerte aus dem vorhandenen Audiopfad auf etwa 20–30 Aktualisierungen pro Sekunde begrenzen. Bei Stille flache Welle, bei Sprache Ausschlag. Pegel allein belegt keine Sprache. Für „Sprache erkannt“ das vorhandene Sprachaktivitätssignal nutzen.
- Nach Freigabe „Transkribiere …“, danach kurz „Fertig“ oder „Vorschau“. Kein Transkript. Bei Esc sofort Ruhe, bei Sperre verbergen. Reduzierte Bewegung respektieren. Keine Daueraufnahme im Leerlauf.
- Position oben oder unten, links, mittig oder rechts plus Abstand und Zielmonitor speichern. Verschieben nur in einem separaten Einrichtungsmodus. Bei Monitorverlust auf sichtbare Standardposition wechseln. Klicks im Normalbetrieb durchreichen.

## Technische Untersuchung

Unter Plasma Wayland [KDE LayerShellQt](https://api.kde.org/legacy/plasma/layer-shell-qt/html/window_8h_source.html) mit passender installierter Qt-6-Version untersuchen. Eigenes Overlay-Fenster, LayerOverlay, keine Tastaturinteraktion, leere Eingaberegion, keine reservierte Desktopfläche. Fokusfreiheit und Klickdurchleitung getrennt prüfen. Einstellungen bleiben normales Fenster. Kein erzwungener Fokuswechsel. Falls nötig Overlay in separatem Qt-Prozess betreiben, nur Status und Pegel übertragen.

Prüfen mit Editor, Browser, Vollbild, mehreren Monitoren, wechselnder Skalierung und Sperrbildschirm. Der Cursor muss im selben Textfeld bleiben, Klicks müssen das Fenster darunter erreichen. Bei fehlender Unterstützung auf Tray zurückfallen. Keine Zusage für jede Vollbildanwendung oder geschützte Systemoberflächen.
