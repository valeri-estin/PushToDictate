# 06 · Vom leeren Verzeichnis zum ersten Test

## Was du vorbereitest

1. ZIP im Projektstamm entpacken. Prüfen, dass docs/README.md direkt erreichbar ist.
2. Projekt in Codex öffnen. Den Auftrag aus [CODEX.md](CODEX.md) senden.
3. Für die spätere Geräteprüfung die Logitech-Maus verbinden, Mikrofon auswählen und ein leeres Editorfenster öffnen. Ein lokales mehrsprachiges whisper.cpp-Modell ist für den Offline-Test ausreichend. Keine API-Schlüssel erforderlich.

## Was Codex vor der Implementierung prüft

Diese lesenden Befehle in der Zielumgebung verwenden. Fehlende Programme einzeln dokumentieren.

```bash
cat /etc/os-release
printf '%s\n' "$XDG_SESSION_TYPE" "$XDG_CURRENT_DESKTOP"
plasmashell --version
cmake --version
c++ --version
apt-cache policy build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev libevdev-dev libsamplerate0-dev libqt6sql6-sqlite wl-clipboard
```

Die Paketliste ist ein Ausgangspunkt. Gegen den realen Build prüfen. Qt Widgets, Multimedia und bei Bedarf DBus, Network, Sql und Test berücksichtigen. Keine GPU-Abhängigkeit für den ersten CPU-Build. Bei fehlender lokaler Sitzung keine Schlussfolgerung über die Maus des Nutzers ziehen.

## Zielbefehle nach Aufbau des Projekts

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure -L headless
```

Codex muss die Zielbefehle an das Repository anpassen und tatsächlich ausführen. Headless-Tests mit Label headless registrieren. Null gefundene Tests gelten als Fehler. Reale Eingabetests getrennt starten. Im Projekt-README den entstandenen Startbefehl, Abhängigkeiten, Modellimport, Autostart und vollständigen Rückbau dokumentieren. Keine Anwendung als root starten.

## Erste lokale Abnahme

In Kate „Anfang | Ende“ eingeben und den senkrechten Strich markieren. Seitentaste halten, „Grüße aus Hannover“ sprechen, loslassen. Erwartet wird ein einzelner erkannter Text zwischen Anfang und Ende. Satzzeichen dürfen abweichen. Mit zweitem Modell wiederholen. Danach im Browser mit Verlauf und schließlich mit absichtlichem Feldwechsel wiederholen. Ergebnisse in [09-protokoll.md](09-protokoll.md) eintragen.
