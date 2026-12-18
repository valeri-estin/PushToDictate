# Entwicklungsauftrag für Codex

## Diesen Prompt im Projektstamm verwenden

> Lies die geltenden AGENTS.md und docs/README.md. Lies danach alle dort verlinkten Dokumente einschließlich settings.example.json. Prüfe Repository, vorhandene Builddateien, Tests, Abhängigkeiten und lokale Änderungen. Erhalte bestehende Arbeit. Implementiere die lokale Push-to-Talk-Anwendung nach docs/07-plan.md. Beginne beim ersten offenen Paket. Arbeite nach jedem erfolgreichen Paket selbstständig weiter. Erstelle ausführbaren Code, Tests und die erforderliche Betriebsdokumentation. Halte die Schnittstellen klein. Prüfe früh beide Wayland-Risiken aus docs/03-linux.md. Wenn Hardware oder die grafische Sitzung fehlen, implementiere die Prüfwerkzeuge und arbeite mit Testadaptern an allen unabhängigen Paketen weiter. Markiere reale Gerätetests als offen. Verwende keine erfundenen Messwerte, Modell-Hashes oder erfolgreich gemeldeten Simulationen als Hardwarebeleg. Keine eigenmächtigen Rechteänderungen, globalen Eingabegriffe oder Downloads großer Modelle. Aktualisiere docs/09-protokoll.md nach jedem Paket. Berichte zum Schluss über Änderungen, ausgeführte Befehle, Testergebnisse, offene Gerätetests und den nächsten konkreten Schritt.

## Arbeitsweise

- Prüfe zu Beginn git status --short und vorhandene Konventionen. Kein Reset, kein automatischer Push. Bestehende Namen und Ziele weiterverwenden.
- Kein zweites Buildsystem. In einem leeren Repository CMake, C++20, Qt 6 Widgets und CTest verwenden. Keine Abhängigkeit von einem Webdienst.
- Lege pro Paket zuerst die Akzeptanztests fest. Führe mindestens die betroffenen Tests aus. Bei fehlenden Bibliotheken genaue Diagnose und reproduzierbare Schritte hinterlassen.
- Ersetze jede Simulation vor Freigabe durch den echten Adapter. Testadapter nur im Testprogramm oder expliziten Diagnosemodus. Niemals echten Mikrofoninhalt in Testprotokolle schreiben.
- Neue Architekturentscheidungen in docs/decisions/ mit Problem, geprüften Optionen, Ergebnis und Rückweg dokumentieren. Dokumentiere konkrete Versionen und Installationswege im Projekt-README.
- Keine automatische Bearbeitung von Systemdateien. Erzeuge bei Bedarf prüfbare Installations- und Deinstallationsanweisungen. Eingabegeräte nur in einer bewusst gestarteten Testsitzung beanspruchen.
- Bei Unterbrechung zuerst Prüfprotokoll und aktuellen Code abgleichen. Nur belegte Ergebnisse übernehmen.


## Ergänzung 1.1

Vor P0 docs/10-sprachen.md und docs/reference/Diktat-Mockup.html lesen. Übernimm die visuelle Struktur, Abstände, violette Wellenform und Bedienwege in native Qt-Widgets. Kein WebView. Die Demo simuliert Geräte und wechselt zwischen Beispieltexten. In Produktion echte Erkennung implementieren. Bei Konflikten haben die textlichen Anforderungen Vorrang. Der dauerhaft sichtbare Widget-Modus aus 11-widget.md bleibt ein Konzept für später.
