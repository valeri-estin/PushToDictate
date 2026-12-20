# 01 · Produkt und Bedienung

## U1 · Erster Start

Ein einziges Hauptfenster mit Seitenleiste und dauerhaft sichtbarer Statuszeile. Zweiter Start öffnet die laufende Instanz. Beim ersten Start führt eine Checkliste durch Mikrofon, Modell, Taste und Einfügetest. Jeder Punkt zeigt „Offen“, „Geprüft“ oder eine konkrete Fehlerhilfe. Einrichtung darf unterbrochen werden. Keine Aufnahme allein durch Start, Aktivierung oder Modellwechsel.

1. Mikrofon wählen. „Pegel testen“ öffnet den Eingang sichtbar für höchstens zehn Sekunden. Keine Speicherung.
2. Modell installieren oder importieren, laden und mit kurzem Diktat im internen Testfeld prüfen.
3. „Taste festlegen“ anklicken. Erst nach Freigabe der auslösenden Taste auf das nächste Ereignis warten. Gerät, Taste und erkannte Freigabe anzeigen. Nach zehn Sekunden abbrechen. Esc erhält die alte Belegung.
4. In einem externen leeren Editor mit dem festen Text „Diktattest – Grüße aus Köln“ die Ausgabe prüfen. Erst nach Bestätigung automatische Ausgabe aktivieren.
5. Bei fehlender Funktion den nutzbaren Modus anzeigen. Ein interner Test ist auch ohne globalen Auslöser möglich.

## U2 · Alltag

Klick in ein Textfeld. Die gebundene Taste startet die Aufnahme sofort. Status und optionaler Ton bestätigen den Start. Loslassen beendet die Audiozufuhr. „Transkribiere …“ bleibt bis zum Ergebnis sichtbar. Danach folgen Ausgabe und Bereitschaft. Kein Enter, kein automatisches Absenden, keine Mausbewegung. Markierter Text kann durch Einfügen ersetzt werden. Hinweis beim Einrichten zeigen.

Bei Esc während Aufnahme oder Berechnung Auftrag verwerfen. Ein späteres Ergebnis darf nicht eingefügt werden. Bei nicht verfügbarem globalem Esc die Einschränkung anzeigen und Abbruch über Tray anbieten. Kein Umschalten durch wiederholtes Drücken. Während der Berechnung neue Tastendrücke ignorieren und „Beschäftigt“ anzeigen.

## U3 · Einstellungen

| Seite | Bedienelemente | Vorgabe |
|---|---|---|
| Allgemein | Autostart, minimiert starten, beim Schließen im Tray bleiben | aus, aus, an |
| Eingabe | Gerät, Seitentaste oder Tastenkombination, neu lernen, testen, pausieren, Esc-Abbruch | unbelegt, Esc an |
| Audio | Systemstandard oder konkretes Mikrofon, Pegeltest, Zeitlimit 10–600 s | Standard, 120 s |
| Modelle | Katalog, lokale Dateien, aktives Modell, Test, Import, Download, Entfernen | Empfehlung small multilingual |
| Erkennung | Sprachen (Mehrfachauswahl), Hardware, Modell im Speicher halten | Deutsch, CPU, an |
| Rückmeldung | Startton, Stoppton, Lautstärke, Overlay, Position | Töne aus, 35 %, Overlay oben mittig |
| Ausgabe | automatisch, nur kopieren oder Vorschau, Einfügekürzel, Zwischenablage wiederherstellen | Vorschau bis Test, Strg+V, Wiederherstellung aus |
| Wörterbuch | Begriffe, Ersetzungen, Aktivierung, Testvorschau | leer, aus |
| Datenschutz | Verlauf, Aufbewahrung, Einträge löschen, Audiodaten nach Verarbeitung verwerfen | Verlauf aus, Audio immer verwerfen |
| Diagnose | Sitzung, Eingabefunktionen, Modell, Audiogerät, letzte Fehlercodes, Test starten | lokal |

Anwenden prüft alle geänderten Werte. Abbrechen stellt den letzten bestätigten Stand wieder her. Änderungen an Gerät, Modell und Ausgabe während eines Auftrags sperren. Ungültige Einstellungen direkt am Feld erläutern. Keine generische Erfolgsmeldung bei fehlender Berechtigung.

## U4 · Hintergrundbetrieb

Tray-Menü mit Status, aktivem Modell, Schnellwechsel installierter Modelle, Pausieren/Fortsetzen, Abbrechen, letztem noch ausstehenden Ergebnis, Einstellungen und Beenden. Bei Pause Bindung freigeben, normale Mausfunktion wiederherstellen und laufende Aufnahme verwerfen. Ohne erreichbares Tray Fenster sichtbar halten. Autostart erst nach abgeschlossener Einrichtung minimieren. Abschalten entfernt nur den eigenen Autostart-Eintrag.

Overlay zeigt Symbol, Text und Aufnahmedauer. Keine Transkripte im Overlay. Kein Fokuswechsel und keine blockierten Klicks. Falls Positionierung oder Fokusfreiheit scheitert, nur Tray-Status verwenden. Status nie ausschließlich per Farbe. Alle Einstellungen per Tastatur erreichbar. Startton darf die Aufnahme nicht verzögern. Stoppton erst nach Schließen des Eingangs.

## U5 · Wörterbuch

Zwei getrennte Listen. Fachbegriffe wie SecuryGo, YubiKey und whisper.cpp als begrenzten Modellhinweis verwenden, sofern vom eingebundenen Backend unterstützt. Keine Garantie für Schreibweise. Ersetzungen laufen nach der Erkennung als literale Ganzwortregeln mit Unicode-Grenzen. Längster Treffer zuerst, keine Kaskaden, Groß-/Kleinschreibung je Regel einstellbar. Leere und doppelte Quellen ablehnen. Vorschau zeigt Vorher und Nachher. Beispiel „Secure Go“ wird „SecuryGo“. „Go“ in „Google“ bleibt unverändert.


## U6 · Sprachen

„Diktat → Sprachen“ und „Modelle → Erkennung → Sprachen“ öffnen dieselbe Auswahl gemäß [Sprachkonzept](10-sprachen.md). Im Testfeld und Verlauf die Sprache des letzten Ergebnisses anzeigen. Die Oberfläche startet unabhängig davon auf Englisch. Unter „General → Interface language“ kann Deutsch gewählt werden. Die Änderung gilt nach dem vollständigen Beenden und Neustarten.
