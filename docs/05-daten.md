# 05 · Daten und Datenschutz

[settings.example.json](settings.example.json) definiert die logischen Startwerte. Bei QSettings die Gruppen auf gleichnamige Schlüssel abbilden. Keine zweite parallel beschreibbare Konfiguration. activeModelId bleibt bis zur ersten erfolgreichen Aktivierung leer. trigger.kind erlaubt unbound, mouse oder keyboard. output.mode erlaubt preview, clipboard oder automatic. backend erlaubt cpu, auto und tatsächlich angebotene GPU-IDs.

## Ablage

| Inhalt | Ort und Lebensdauer |
|---|---|
| Einstellungen | QSettings im Benutzerprofil, versioniert |
| Modelle und Katalogmetadaten | QStandardPaths AppLocalDataLocation unter models/ |
| Audio | ausschließlich Arbeitsspeicher, nach Erfolg, Fehler und Abbruch freigeben |
| Zurückgehaltenes Ergebnis | ein RAM-Eintrag, nach Übernahme, Verwerfen, Sperre, Beenden oder fünf Minuten löschen |
| Verlauf | nur nach Einwilligung, lokale SQLite-Datei im Anwendungsdatenverzeichnis |
| Diagnose | begrenzter RAM-Puffer, Export nur manuell |

Bei einem offenen Vorschauergebnis bleiben weitere Diktate möglich. Weitere zurückgehaltene Texte werden in demselben RAM-Eintrag sichtbar ergänzt, der fünf Minuten nach dem ersten Ergebnis abläuft. Die Vorschau bietet Kopieren und Verwerfen an; ältere Vorschautexte werden nie automatisch mit einem neuen Diktat in ein externes Ziel eingefügt. Geschützte Ziele nie im Verlauf speichern. Keine Transkripte, Audioinhalte, Tastatureingaben, Fenstertitel oder Clipboard-Inhalte in Logs. Keine Telemetrie. Modellbezug ist die einzige vorgesehene Netzfunktion. Kein Cloud-Fallback.

Verlauf nach Aktivierung nur für regulär abgeschlossene Diktate. Felder ID, Zeitpunkt UTC, Text, Sprache, Modell-ID und Dauer. Anzeige in lokaler Zeit. Suche, Kopieren, einzeln löschen und „Alle löschen“ mit Bestätigung. Aufbewahrung 1, 7 oder 30 Tage. Beim Start und täglich bereinigen. Beim Deaktivieren auf vorhandene Daten hinweisen und Löschen anbieten. Klartextspeicherung und möglichen Verlauf des KDE-Zwischenablage-Managers deutlich erklären. Keine Garantie einer forensisch sicheren Löschung.

Verzeichnisse nur für den Benutzer zugänglich, lokale sensible Dateien mit eingeschränkten Rechten. Vor Migration Sicherung der Konfiguration. Unbekannte neuere Version nicht überschreiben. Bei Defekt sichere Vorgaben und Wiederherstellung anbieten. Keine automatische Rechteerweiterung. Optionalen Helfer auf eigene Sitzung, zugelassenes Gerät und eng begrenzte Aktionen beschränken. Keine generische Eingabe- oder Shell-Schnittstelle.


Die Beispielkonfiguration zeigt das Dreisprachenprofil. Für Neuinstallationen gilt Deutsch aus U3. Schema 2 und Migration siehe [Sprachen](10-sprachen.md). Im Verlauf den tatsächlich verwendeten Sprachcode je Auftrag speichern.
