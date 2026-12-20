# Lokales Diktat unter KDE Plasma

Spezifikation 1.1 · Zielsystem Debian 13, KDE Plasma, Wayland · Oberfläche Englisch (Standard) oder Deutsch

Halte eine Seitentaste gedrückt, sprich und lasse los. Die Anwendung schreibt den erkannten Text genau einmal in das weiterhin aktive Eingabefeld. Sie sendet keine Nachricht ab. Die Erkennung läuft lokal mit whisper.cpp.

## Einstieg

Die [Projekt-README](../README.md) beschreibt die vollständige Installation, den Start und die Einrichtung der nativen Anwendung. Diese Dokumente ergänzen die Anleitung um die verbindliche Produktspezifikation, Architektur, Implementierungsplanung und Abnahme. Modellgewichte werden bei Bedarf über die Anwendung installiert oder importiert.

1. [Auftrag für Codex](CODEX.md) enthält den kopierbaren Startprompt.
2. [Produkt und Oberfläche](01-produkt.md) legt Verhalten und Voreinstellungen fest.
3. [Modellverwaltung](02-modelle.md) beschreibt Auswahl, Prüfung und Wechsel.
4. [Linux-Integration](03-linux.md) behandelt die zwei kritischen Systemtests.
5. [Architektur](04-architektur.md) definiert Zustände und Schnittstellen.
6. [Daten und Datenschutz](05-daten.md) ergänzt die [Beispielkonfiguration](settings.example.json).
7. [Einrichtung](06-setup.md) trennt lokale Vorbereitung und Agentenarbeit.
8. [Arbeitspakete](07-plan.md) geben Reihenfolge und Abnahmekriterien vor.
9. [Tests](08-tests.md) und [Prüfprotokoll](09-protokoll.md) dokumentieren Nachweise.

10. [Mehrsprachige Erkennung](10-sprachen.md) ist verbindlich für alle Erkennungspfade.
11. [Interaktives UI-Mockup](reference/Diktat-Mockup.html) ist die visuelle Referenz.
12. [Schwebendes Widget](11-widget.md) beschreibt eine spätere Erweiterung.

13. [Detaillierter Implementierungsplan](IMPLEMENTATION_PLAN.md) und [Sicherheitsgrenzen](security.md).

## Verbindlichkeit

Alle in 01 genannten Funktionen gehören zum Zielumfang. „Optional“ bedeutet vom Nutzer abschaltbar. Der erste durchgängige Prototyp ist ein Zwischenziel. Technische Empfehlungen dürfen nach dokumentiertem Test geändert werden. Änderungen am Aufnahmeverhalten, Schutz vor falschem Einfügen oder lokalen Betrieb erfordern eine explizite Entscheidung.

Die größte Unsicherheit ist die Kombination aus globaler Maustaste, Unterdrückung der Browsernavigation und sicherer Ausgabe unter Wayland. Zuerst mit festem Testtext prüfen. Ein Kopiermodus allein erfüllt das Hauptziel nicht.

## License

The project uses [GNU GPL version 3 only](../LICENSE) (`GPL-3.0-only`). Preserve the applicable third-party notices when distributing builds.
