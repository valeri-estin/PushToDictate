# 10 · Mehrere Diktatsprachen

## S1 · Bedienablauf

Öffne in der [HTML-Referenz](reference/Diktat-Mockup.html) die Schaltfläche „DE · EN · IT“. Deutsch, Englisch und Italienisch sind für die Demo vorausgewählt. Deaktiviere Italienisch, übernimm und öffne die Auswahl unter Modelle erneut. Beide Ansichten müssen DE · EN zeigen. Mit „Abbrechen“ oder Esc bleibt der bestätigte Stand erhalten.

- In der Desktop-App alle vom Backend unterstützten Sprachen mit lokalisiertem Namen und Kürzel anbieten. Lange Listen durchsuchbar machen. Bereits gewählte Einträge bleiben beim Filtern erhalten. Auswahl per Maus und Leertaste, Übernahme per Enter.
- Eine Auswahl bedeutet feste Sprache. Ab zwei Einträgen pro Aufnahme automatisch innerhalb der Auswahl erkennen. Keine Mehrfachübersetzung. Anzeige bis drei Codes, danach „+N“ mit vollständiger Liste als Tooltip und zugänglicher Beschreibung.
- „Alle automatisch erkennen“ ist ein separater Modus. Er deaktiviert die Einzelhäkchen und erhält die letzte Auswahl zum Zurückwechseln. Ohne Häkchen und ohne Alle-Modus ist Übernehmen gesperrt.
- Während laufender Aufnahme, Berechnung und Modellwechsel Änderungen sperren. Bei inkompatiblem Modell Auswahl nicht still reduzieren. „Mehrsprachiges Modell wählen“ anbieten.
- Die Demo enthält fünf Sprachen. Bei wiederholtem Diktieren erscheinen Beispieltexte der Reihe nach. Diese Reihenfolge hat in der echten App keine Bedeutung.

## S2 · Daten und Migration

Schema 2 verwendet speech.languageMode mit selected oder auto und speech.languages als Liste eindeutiger, vom Backend unterstützter Codes. Neuinstallation selected mit [„de“]. Das Beispielprofil enthält de, en und it. In auto darf die gemerkte Liste leer sein. In selected ist mindestens ein gültiger Code erforderlich. Version 1 vor Änderung sichern. Einzelcode unter speech.language als Liste übernehmen, auto nach auto migrieren. Ungültige Werte mit Reparaturhinweis anzeigen. Erst nach gültiger Prüfung atomar speichern. Bei Neustart beide Ansichten aus derselben Konfiguration aufbauen.

## S3 · Erkennungslogik

1. Auftrag erhält unveränderliche Kopie der Konfiguration. Stille und Fehldruck vor der Erkennung verwerfen. Sprache jedes Diktats neu bestimmen. Früherer Text und frühere Sprache dürfen das Ergebnis nicht erzwingen.
2. Bei genau einer ausgewählten Sprache diese direkt an whisper.cpp übergeben. Im Modus auto alle verfügbaren Kandidaten zulassen. Im Mehrfachmodus die von whisper.cpp gelieferten Sprachwerte auf die aktivierten Codes begrenzen.
3. Für die verwendete Revision [whisper.h](https://github.com/ggml-org/whisper.cpp/blob/master/include/whisper.h) prüfen. Im Worker Mel-Daten erzeugen, whisper_lang_auto_detect oder passende State-Variante aufrufen. Speicher für whisper_lang_max_id() + 1 Werte bereitstellen. Rückgabewert prüfen, Codes über whisper_lang_id zuordnen. Ungültige Indizes, leere oder nicht endliche Werte als Fehler behandeln.
4. Kandidat mit höchstem zulässigem Wert gewinnt. Die ungekürzte Verteilung für Plausibilitätsprüfung verwenden. Liegt der globale Gewinner außerhalb der Auswahl, ist der Abstand zu klein oder die Aufnahme für belastbare Erkennung zu kurz, nur Vorschau mit „Sprache prüfen“ anbieten. Keine automatische Ausgabe bei einem Gleichstand. Schwellen anhand kurzer und langer Testaufnahmen kalibrieren und dokumentieren. Bis zur Kalibrierung unsichere Fälle konservativ behandeln.
5. Mit dem ermittelten Einzelcode einmal transkribieren, Übersetzung aus. Kein vollständiger Transkriptionslauf pro Sprache. Vor Ausgabe Fokus erneut prüfen. Bei Unsicherheit nur Text zurückhalten, Audio wie bisher freigeben. Nutzer kann die Sprache fest einstellen und erneut diktieren. Bei Erkennungsfehler keine Sprache erfinden.
6. Ein Auftrag hat eine dominante Sprache. Wechsel zwischen getrennten Diktaten ist Pflicht. Ein Sprachwechsel mitten im Satz ist kein zugesichertes Merkmal. Gemischte Sätze separat evaluieren.

## S4 · Beispiel für einen automatisierten Test

Simulierte Werte de 0,07, en 0,21, it 0,70 und fr 0,02. Bei de/en/it muss it an die Transkription gehen. Bei de/en ist en der beste zulässige Kandidat, die Ausgabe bleibt wegen des stärkeren ausgeschlossenen it in der Vorschau. Ausschließlich de erzwingt Deutsch ohne Erkennung.
