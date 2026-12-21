# 07 · Umsetzungsplan für Codex

Jedes Paket endet mit kompilierbarem Stand, relevanten Tests und aktualisiertem Protokoll. Ein offener Hardwaretest blockiert die Freigabe der betreffenden Funktion. Andere Pakete parallel dazu weiterentwickeln.

| Paket | Lieferung | Abnahme |
|---|---|---|
| P0 | Repository prüfen, CMake-Ziele, Testläufer, Diagnose der Sitzung | sauberer CPU-Build und mindestens ein echter Test |
| P1 | Diagnose für globale Taste, Freigabe, Unterdrückung und Testtext | T01–T04, T10 und konkrete Entscheidung pro Ausgabemodus |
| P2 | Zustandsautomat, Testadapter, Auftragssperre, Abbruch, Einzelinstanz | T05–T07, T19 |
| P3 | Mikrofon, Formatumwandlung, lokale Modellwahl, whisper.cpp, internes Testfeld | T08, T09, T11, T12 |
| P4 | durchgängiges Diktat in externem Editor mit Tray und Fokusprüfung | T01–T12 im Zusammenspiel, verbleibende Grenzen benennen |
| P5 | Katalog, Import, Download, Wechsel, Warmhalten, GPU-Auswahl | T13–T16, T23 |
| P6 | vollständige Einstellungsseiten, Töne, Overlay, Autostart, Wörterbuch, Verlauf | T17–T22 |
| P7 | Installations- und Rückbauanleitung, Offline- und Dauertest | T24–T26, vollständige Matrix erneut prüfen |

## Fertigstellung

- P4 ergibt den ersten nutzbaren Prototyp. P5 bis P7 bleiben Teil des Auftrags.
- Leere Testadapter, hart codierte Demoausgaben und sichtbare Schalter ohne Wirkung schließen die Freigabe aus.
- Für jeden nicht verfügbaren Systempfad Ursache und Ausweichmöglichkeit in der UI zeigen. Die automatische Ausgabe pro Zielanwendung separat bewerten.
- Vor Abschluss Build aus neuem Verzeichnis, alle automatisierten Tests, lokaler Gerätebericht und Liste offener Einschränkungen. Fehlende Hardwarebelege ausdrücklich kennzeichnen.


## Ergänzung 1.1

P2 umfasst Schema 2 und Auswahlvalidierung. P3 umfasst S3 mit Testadapter und echtem Modell. P4 prüft den Sprachwechsel ohne Neustart. P5 und P6 verwenden dieselbe Mehrfachauswahl. Vor P7 T27–T33 ausführen. Die dauerhafte Widget-Variante gehört nicht zur Abnahme von P7.

## Linux compatibility and distribution backlog

1. Validate the current desktop probes on Fedora KDE and Kubuntu, then GNOME
   on Ubuntu and Fedora. Record the version, session, permissions, fallback
   and real test results for each combination. Track X11 separately.
2. **Deferred installer** — evaluate a self-contained Linux download and
   native distribution packages. Bundle redistributable runtime libraries,
   check the target's remaining prerequisites, verify artifacts and support
   removal. Require explicit consent for optional system changes.
3. **Deferred first-run wizard** — reuse the read-only diagnostics, explain
   unavailable features, guide permissions and explicit model selection, then
   test a shortcut and Unicode paste. Keep manual preview usable if skipped.

## Windows development

The Windows adapter supports a configurable global dictation shortcut.
Follow [Windows verification](windows.md) for live checks. Validate guarded direct output in native
Edit and RichEdit fields. Verify empty and populated web inputs with default
accessibility settings in target browsers and Electron apps. Preserve preview
for selections and unsupported custom editors. Windows includes the recording overlay, optional login startup and tray controls. A portable x64 ZIP is built and checked in Windows CI. Clean-device verification, release signing and the installer remain open.
