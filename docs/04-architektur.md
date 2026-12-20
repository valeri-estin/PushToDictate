# 04 · Architektur und Ausführungsmodell

## A1 · Projektaufteilung für neue Repositories

| Pfad | Verantwortung |
|---|---|
| src/app | Start, Einzelinstanz, Abhängigkeiten, Beenden |
| src/core | Zustandsautomat, Auftrags-ID, Fristen, Entscheidungen ohne GUI |
| src/ui | Qt Widgets, Tray, Overlay, Einrichtung |
| src/platform/linux | Auslöser, Fokus, Sitzung, Ausgabe, Autostart |
| src/audio | Qt Multimedia, Kanalumwandlung, Resampling, Pegel |
| src/models | Katalog, Installation, Integritätsprüfung, Aktivierung |
| src/speech | whisper.cpp-Adapter und Worker |
| src/text | Wörterbuch, Normalisierung |
| src/storage | Einstellungen und optionaler Verlauf |
| tests | Unit-, Integrations- und Gerätetests getrennt |
| tools | Diagnoseprogramme für L1 und Audio |
| packaging | Desktop-Datei, Icons, optionale Helferinstallation |

Kernlogik hängt nur von schmalen Schnittstellen ab. Qt-Hauptthread besitzt UI und Clipboard. Audio-Callback kopiert ausschließlich Daten in einen begrenzten Puffer. Worker verarbeitet Audio, Modell und Inferenz außerhalb des UI-Threads. Ein Kontext bearbeitet höchstens einen Auftrag gleichzeitig. Download und Hashprüfung blockieren das Diktat nicht.

## A2 · Verträge

- Trigger meldet pressed, released, cancel, disconnected mit Gerätekennung und monotoner Zeit. Capability-Report trennt globale Erkennung, Loslassen, Unterdrückung und Esc.
- AudioCapture.start(id, device) meldet started oder Fehler. stop(id) liefert genau einen finalen Puffer. discard(id) löscht Puffer auch bei ausstehendem Start.
- ModelManager.activate(modelId, backend) liefert effektives Backend oder Fehler. SpeechEngine.transcribe(id, pcm, options, cancellation) liefert Text oder typisierten Fehler. Keine direkten UI-Aufrufe.
- FocusGuard.snapshot und validate liefern gleiches Ziel, verändert, geschützt oder unbekannt. Output.deliver liefert angefordert, kopiert, zurückgehalten oder fehlgeschlagen. Keine automatische Wiederholung.
- Controller serialisiert Ereignisse. Jede asynchrone Antwort trägt die ursprüngliche ID. Abbruch invalidiert die ID vor Aufräumarbeiten. Ein Ergebnis darf die Ausgabegrenze höchstens einmal passieren.

## A3 · Zustände

| Zustand | Ereignis | Aktion und Folgezustand |
|---|---|---|
| Einrichtung | Voraussetzungen erfüllt | Bereit |
| Bereit | gültiger Druck | ID, Ziel und Einstellungen fixieren, Eingang öffnen, Startet |
| Startet | Eingang offen | Anzeige aktualisieren, Aufnahme |
| Startet | bereits losgelassen | verspäteten Start schließen, Bereit |
| Aufnahme | Loslassen | Eingang stoppen, Puffer abschließen, Verarbeiten |
| Aufnahme | Zeitlimit | Eingang stoppen, Ergebnis nur zur Vorschau, Freigabe abwarten |
| Verarbeiten | leer oder Stille | Hinweis, Bereit |
| Verarbeiten | Text | Regeln anwenden, Ziel prüfen, Ausgabe |
| Ausgabe | abgeschlossen oder zurückgehalten | Audio freigeben, Bereit |
| aktiver Auftrag | Abbruch, Gerätausfall, Sperre | invalidieren, schließen, verwerfen, Bereit oder Einrichtung |
| beliebig | Pause oder Ende | alle Aufträge verwerfen, Bindung lösen, Pausiert oder Ende |
| Pausiert | Fortsetzen | Fähigkeiten erneut prüfen, Einrichtung oder Bereit |

Nach jedem Abbruch auf tatsächliche Freigabe warten. Fehlt diese wegen Geräteverlust, Adapter neu initialisieren. Bei bereits versendetem Einfügebefehl kein automatisches Undo. Bei belegtem Worker neue Aufnahmen bis zur Freigabe blockieren. Fehlercodes wie AUDIO_LOST, MODEL_INVALID, INPUT_DENIED, TARGET_CHANGED und OUTPUT_UNKNOWN mit deutscher Abhilfe anzeigen.

## A4 · Signalweg

Geräteformat aushandeln und protokollieren. Mehrkanalton verzerrungsarm in Mono mischen. Mit zustandsbehaftetem Resampler auf 16 kHz Float32 im Bereich −1 bis +1 umsetzen. Restdaten beim Stopp ausgeben. Keine WAV-Datei im Normalbetrieb. Bei 120 s benötigt der Zielpuffer 7.680.000 Bytes. Bei Überlauf abbrechen statt Teile zu verschlucken.

Unter 150 ms als Fehldruck behandeln. Stille mit getesteter Sprachaktivitätserkennung aussortieren. Leise Wörter und kurze Antworten wie „Ja“ separat prüfen. Keine erfundenen Standardtexte bei leerem Ergebnis. UI-Töne vom Mikrofonpfad trennen. Keine Audioaufzeichnung im Leerlauf. Startlatenz und abgeschnittene erste Silbe mit echtem Gerät messen.

whisper.cpp als Bibliothek mit festgelegter Revision einbinden. Sprachentscheidung nach 10-sprachen.md vor jeder Transkription, ausgewählte Codes im Auftrag fixieren, Übersetzung aus, keine Zeitstempel im Ausgabetext, kein Kontext früherer Diktate. Segmente in Reihenfolge verbinden, innere Leerzeichen und Umlaute erhalten. Kein Shell-Aufruf mit Nutztext. Abbruchfunktion der gewählten Revision prüfen. Bei fehlender Unterbrechbarkeit Ergebnis konsequent verwerfen.

## A5 · Desktop services

The [platform services decision](decisions/0002-platform-services.md) describes
the implemented boundary. The Qt window receives services at construction.
The Linux factory owns native connections, the overlay process and desktop
settings integration. Shared code retains the job lifecycle, confirmation
policy, preview and the choice of a single output route per job. The Qt-free
controller stays in `ptd_core`. Desktop availability never establishes permission
to insert text.
