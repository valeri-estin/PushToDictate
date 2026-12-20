# 08 · Abnahmetests

A = automatisiert mit kontrollierten Adaptern. G = zusätzlich am Zielgerät. Für Textausgabe zuerst deterministischen Testtext verwenden. Spracherkennung getrennt messen.

| ID | Art | Versuch und erwartetes Ergebnis |
|---|---|---|
| T01 | G | Logitech-Seitentaste zehnmal im Browser drücken und lösen. Zehn vollständige Paare, keine Navigation. |
| T02 | G | Während Bindung bewegen, klicken, scrollen. Nach Pause und Prozessende funktionieren auch beide Seitentasten normal. |
| T03 | G | Kate, Browser und Electron einzeln prüfen. Umlaute und ß genau einmal am Cursor, kein Enter. |
| T04 | A+G | Wechsel in ein anderes Fenster, in ein zweites Feld derselben Seite und zurück. Keine automatische Ausgabe nach Wechsel. |
| T05 | A | Druck, Wiederholung, Loslassen, zweites Loslassen. Genau ein Auftrag. Bei Loslassen vor Mikrofonstart kein offener Eingang. |
| T06 | A+G | Esc während Aufnahme und während Inferenz. Spätes Ergebnis erzeugt weder Ausgabe noch Verlauf. |
| T07 | A+G | Bluetooth trennen oder Sitzung sperren. Aufnahme stoppt, keine verspätete Ausgabe nach Wiederverbindung. |
| T08 | A | 48-kHz-Stereo und 44,1-kHz-Mono mit verschiedenen Blockgrößen einspeisen. Je Sekunde rund 16.000 endliche Mono-Samples nach Flush. |
| T09 | A+G | Stille, Fehldruck, leises „Ja“, erstes Wort ohne Pause und Zeitlimit testen. Keine Halluzination bei Stille, kurze Sprache bleibt erhalten. |
| T10 | G | Passwortfeld, unbekanntes Ziel und Terminal prüfen. Keine automatische Übertragung. |
| T11 | G | Lokale deutsche Aufnahme mit mehrsprachigem Modell und deaktiviertem Netz verarbeiten. Sinn und Sprache bleiben erhalten. |
| T12 | A+G | Mikrofon blockieren oder entfernen. Verständliche Meldung, kein Wechsel auf unerwartetes Gerät, erneute Auswahl möglich. |
| T13 | A+G | Zwei Modelle installieren, in UI und Tray wechseln, Neustart. Letztes erfolgreich aktiviertes Modell bleibt gewählt. |
| T14 | A | Defekte Datei, falscher Hash, zu wenig Speicher, Abbruch. Keine beschädigte Installation, bisheriges Modell bleibt nutzbar. |
| T15 | A | Wechsel während Aufnahme, Löschen des aktiven Modells und .en mit Deutsch verhindern. |
| T16 | A+G | GPU-Ausfall simulieren und CPU-Betrieb prüfen. Tatsächliches Backend stimmt mit Anzeige überein. |
| T17 | A+G | Zwischenablage während Inferenz und nach eigenem Schreibvorgang ändern. Keine verspätete Wiederherstellung über neue Daten. |
| T18 | A | Wörterbuch mit überlappenden Regeln und Unicode prüfen. Keine Mehrfachersetzung. |
| T19 | G | Zweite Instanz, Autostart an und aus, Schließen ohne Tray. Genau eine erreichbare Instanz. |
| T20 | A | Verlauf aus, an, Ablauf, Einzel- und Gesamtlöschung. Keine Transkripte in Logs. |
| T21 | G | Töne und Overlay umschalten. Keine Fokusübernahme, kein fehlendes erstes Wort, sichtbarer Aufnahmezustand. |
| T22 | A | Voreinstellungen, ungültige Werte, Migration und neuere Konfigurationsversion testen. Keine stillen Datenverluste. |
| T23 | A+G | Warmhalten abschalten. Nach Entladen erneut diktieren. Aufnahmebeginn geht beim Laden nicht verloren. |
| T24 | G | 50 Diktate mit wechselnder Dauer. Keine Doppeltexte, hängende Taste oder dauerhaft geöffneter Eingang. |
| T25 | G | Ohne Netzwerk starten, Modell wechseln und diktieren. Keine Netzabhängigkeit oder stillen Downloads. |
| T26 | G | Anwendung und gegebenenfalls Helfer entfernen. Autostart und Bindung verschwinden, externe Modelle bleiben unverändert. |

## Leistung vergleichen

Mit identischer eigener Sprachprobe pro Modell einen Kaltstart und zehn warme Durchläufe messen. Jeweils Modell-ID, Variante, Backend, CPU/GPU, Dauer, Ladezeit, Zeit vom Loslassen bis Ausgabeanforderung, Spitzenspeicher und erkennbare Wortfehler dokumentieren. Median und Maximum vergleichen. Keine Modellempfehlung allein anhand der Größe. Diagnosewerte ohne Transkript exportieren.


## Mehrsprachigkeit

| ID | Art | Versuch und erwartetes Ergebnis |
|---|---|---|
| T27 | A | Leere Auswahl sperren, Abbruch erhält Zustand, beide Ansichten synchron. |
| T28 | A | Schema 1 mit de, it und auto migrieren, Neustart und ungültige Werte prüfen. |
| T29 | A | Werte aus S4 und Gleichstand testen. Kein ausgeschlossener Code, bei Unsicherheit keine automatische Ausgabe. |
| T30 | G | DE, EN, IT und wieder DE in vier getrennten Aufnahmen offline diktieren. Originalsprache, keine Übersetzung, kein Neustart. |
| T31 | A+G | .en nur mit festem en akzeptieren. Mehrfachauswahl und auto erhalten bei Konflikt den alten Zustand. |
| T32 | A+G | Stille, „OK“, Fremdsprache und Erkennungsfehler testen. Keine erzwungene automatische Ausgabe bei Unsicherheit. |
| T33 | A | Alle-Modus ein und aus, Auswahl erhalten. Sprachwechsel während Auftrag blockieren. Einzelcode überspringt Spracherkennung. |

## Desktop adapter regression checks

Run `just core-test`, `just platform-test`, `just check` and `just lint`.
Verify that the native run includes both portal and Fcitx5 tests when the
optional development packages and daemon are present. Check the results in
[the validation log](09-protokoll.md). The common test uses synthetic strings,
temporary settings and an offscreen window. No actual shortcut or microphone
is needed.

For a real KDE comparison, quit the previous instance from the tray first.
Start the freshly built application. Confirm saved language, device, model,
shortcut and output route. Test the shortcut without audio, then record a
short, non-sensitive phrase. Check the overlay, tray, pause and resume. Test
the selected output route first in a blank local document. Verify one insertion
and no Enter. Switch fields during a second recording and verify no insertion.
Use a disposable protected field and lock the session during a separate test.
Test Kate with the portal and Brave and Codex with Fcitx5 only after explicit
approval for each adapter change. Restore the original selection and confirm
the test again. Check startup and tray recovery on the next login.

## Linux CI

The [workflow](../.github/workflows/linux-ci.yml) runs on pushes to
`codex/**`, `development` and `production`, and on pull requests targeting
either long-lived branch. Manual dispatch becomes available once the workflow
is on the default branch. Each job builds a separate x86-64 container using
the distribution's own packages. Debian 13, Ubuntu 26.04 and Fedora 44 use
release tags. Arch Linux and openSUSE Tumbleweed follow rolling releases.

Each job runs `just core-test` and `just check`. Missing headless tests or
missing AT-SPI or LayerShellQt support fail the job. A green run verifies
compilation and headless behavior on a shared Ubuntu kernel. Live Wayland
shortcuts, microphone capture, overlay placement and insertion into desktop
applications still require the device tests above.

To reproduce a committed revision with Docker, change the image argument
to any matrix entry as needed.

```bash
git archive HEAD | docker build --build-arg DISTRO=debian:13-slim \
  --file tools/ci/Dockerfile --tag pushtodictate-ci -
docker run --rm --cap-drop=ALL --security-opt=no-new-privileges pushtodictate-ci
```
