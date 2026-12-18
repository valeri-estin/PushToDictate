# 02 · Modellauswahl und Lebenszyklus

## M1 · Auswahl in der UI

Oben steht „Aktiv“ mit exaktem Modellnamen, Variante, Sprache, tatsächlichem Backend und Ladezustand. Darunter ein Auswahlfeld „Installierte Modelle“ und „Aktivieren“. Eine Auswahl markiert zunächst einen Kandidaten. Der aktive Eintrag bleibt bis zur erfolgreichen Aktivierung sichtbar. Dieselbe Auswahl ist über das Tray erreichbar. Der Nutzer kann zwischen zwei installierten Modellen ohne Neustart wechseln.

Die zweite Ansicht „Weitere Modelle“ zeigt pro Zeile Name, Variante, Sprachumfang, Downloadgröße, lokalen Status und passende Aktion. Filter für installiert, mehrsprachig und quantisiert. Keine erfundenen RAM- oder Geschwindigkeitswerte. Ladezeit und Verarbeitungszeit nach einem lokalen Test anzeigen.

| Kandidat | Einsatz für den ersten Vergleich |
|---|---|
| tiny, base | kurze Tests auf schwächerer Hardware |
| small | empfohlener Start für Deutsch |
| medium | Vergleich der Erkennung bei längeren Diktaten |
| large-v3, large-v3-turbo | Vergleich bei ausreichenden Ressourcen |

Nur mit der eingebundenen Revision geprüfte Varianten freigeben. Quantisierte Varianten als eigene IDs behandeln. Englischmodelle mit .en nur für die Einzelauswahl Englisch zulassen. Bei Konflikt die bisherige Kombination erhalten und einen Wechsel anbieten. Bei automatischer Spracherkennung nur mehrsprachige Modelle zulassen. Sprache und Modell unabhängig speichern. Übersetzung stets aus. Bei unbekannter Sprachfähigkeit eines Imports explizite Bestätigung und Test verlangen.

## M2 · Installation

- Einen versionierten Katalog mitliefern. Pro Eintrag stabile ID, Anzeigename, Format, Variante, Sprachklasse, Dateiname, erwartete Bytes, SHA-256, HTTPS-Quelle mit festem Versionsbezug, Lizenzhinweis und getestete whisper.cpp-Revision erfassen. Keine Platzhalter als produktive Einträge. Fehlt ein verifizierter Wert, Download deaktivieren und Import anbieten.
- Keine Netzabfrage beim Öffnen. Vor Download Quelle, Größe, Ziel und freien Speicher zeigen. Erst nach Klick starten. Fortschritt in Bytes und Prozent, Abbruch und Wiederholen anbieten. Nur zulässige HTTPS-Ziele und geprüfte Weiterleitungen. Keine entfernten Dateinamen als Pfade übernehmen.
- In eine eigene temporäre Datei im Zielverzeichnis streamen. Größenlimit durchsetzen. Länge und SHA-256 gegen Katalog prüfen. Erst danach atomar umbenennen. Bei Abbruch, Speicherfehler oder falscher Prüfsumme Teilstand entfernen. Gültige bestehende Datei erhalten.
- „Lokale Datei importieren“ funktioniert offline. Nur reguläre, lesbare, kompatible whisper.cpp-Modelldateien aus vertrauenswürdiger Quelle verwenden. In den verwalteten Speicher kopieren, Hash berechnen, Duplikat erkennen, isolierten Probeladevorgang durchführen. Ein selbst berechneter Hash belegt keine Herkunft. Unbekannte Dateien entsprechend kennzeichnen. Externe Originale niemals löschen.
- Zustände je Datei sind verfügbar, lädt herunter, prüft, installiert, lädt in Speicher, aktiv oder fehlerhaft. Download allein wechselt das aktive Modell nicht.

## M3 · Aktivierung als Transaktion

1. Nur im Leerlauf wechseln. Bei laufendem Download eines anderen Modells darf das aktive Modell weiter diktieren.
2. Alte Modell-ID und Backend merken. Neue Aufträge sperren. Integrität und Sprachkombination prüfen.
3. Kandidaten im Worker laden und mit lokalem Testsignal auf erfolgreiche Inferenz prüfen. Kein bestimmtes Wort bei Stille erwarten. Bei engem Speicher vorher alten Kontext freigeben.
4. Bei Erfolg erst Konfiguration dauerhaft schreiben, dann aktive Anzeige und Worker umschalten. Alten Kontext freigeben. Bei Fehler alten Kontext behalten oder erneut laden. Scheitert auch das, Zustand „Modell erforderlich“ und Reparaturaktion zeigen.
5. Bei deaktiviertem Warmhalten nach Prüfung entladen. Nächste Aufnahme sofort puffern und Modell parallel laden. Nach dem Auftrag entladen. Aktiv und im RAM geladen getrennt anzeigen.
6. Bei Neustart letzte erfolgreiche Auswahl verwenden. Fehlende Datei melden. Kein stiller Download oder Wechsel. Aktive und gerade verwendete Dateien gegen Löschen sperren. Entfernen inaktiver Kopien mit Name und Größe bestätigen.

## M4 · CPU und GPU

CPU ist der Referenzpfad. „Automatisch“, „CPU“ und verfügbare GPU-Backends anzeigen. Erst nach Build- und Laufzeitprüfung aktivieren. GPU-Fehler sichtbar melden. Bei Automatik einmal CPU versuchen, bei expliziter GPU-Wahl Wechsel anbieten. Keine doppelte Ausgabe bei Wiederholung. Testfunktion misst Laden, Audiolänge und Inferenzzeit getrennt. Dieselbe Aufnahme für Vergleiche nur auf ausdrücklichen Testwunsch im RAM halten und beim Schließen des Tests verwerfen.

Referenz für den Katalog und die Formate [whisper.cpp Modelle](https://github.com/ggml-org/whisper.cpp/blob/master/models/README.md). Vor Implementierung auf die tatsächlich eingebundene Revision beziehen.
