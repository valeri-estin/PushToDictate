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

## Optionale direkte Textausgabe über Fcitx5

Die bisherige Portal-Ausgabe bleibt als auswählbarer Ausgabeweg erhalten. Das Fcitx5-Add-on läuft im bereits vom Desktop gestarteten Eingabemethodenprozess des Benutzers und benötigt keine Geräteberechtigungen oder Root-Rechte zur Laufzeit.

1. Auf Debian 13 die zusätzlichen Pakete installieren:

   ```sh
   sudo apt install fcitx5 fcitx5-config-qt fcitx5-frontend-qt6 fcitx5-frontend-gtk3 fcitx5-frontend-gtk4 libfcitx5core-dev
   ```

2. Im Projektverzeichnis `just build` ausführen, sofern das aktuelle Add-on noch nicht gebaut ist. `just install-fcitx5` installiert die gemeinsame Bibliothek und die Add-on-Beschreibung mit Administratorrechten in die Debian-Fcitx5-Verzeichnisse und verifiziert, dass die installierte Bibliothek mit dem aktuellen Build übereinstimmt. Die übrige Anwendung läuft unverändert unter dem Benutzerkonto.
3. Die KDE-Systemeinstellungen öffnen und nach **Virtuelle Tastatur** suchen (direkt: `systemsettings kcm_virtualkeyboard`). **Fcitx 5** auswählen und **Anwenden**. Wenn Fcitx5 bereits läuft, erst die bisherige Eingabemethode lösen und dann Fcitx 5 erneut auswählen, damit das installierte Add-on geladen wird. KWin muss die Eingabemethode starten.
4. PushToDictate neu starten. Unter **Textausgabe** auf **Fcitx5 verbinden · direkte Textausgabe** klicken. Der Status muss **Fcitx5 verbunden** anzeigen. Anschließend den normalen Einfügetest mit der Diktattaste in einem leeren Eingabefeld ausführen. Erst das sichtbare Testergebnis bestätigen, dann ein echtes Diktat versuchen. Kate, Brave und Codex einzeln testen; eine verbundene Eingabemethode gewährleistet noch keinen Eingabekontext in jeder Anwendung.
5. Falls native Chromium-/Electron-Anwendungen keinen Eingabekontext bereitstellen, separat deren Wayland-IME-Unterstützung prüfen. Der jeweils zugängliche Portal- oder Vorschaupfad bleibt nutzbar. Die Fcitx5-Dokumentation beschreibt die Desktop- und Toolkit-Unterschiede: [Using Fcitx 5 on Wayland](https://fcitx-im.org/wiki/Special:MyLanguage/Using_Fcitx_5_on_Wayland).

Rückbau: In PushToDictate **Freigabe zurückziehen** oder **Tastatursimulation freigeben** auswählen, in KDE die zuvor verwendete virtuelle Tastatur wiederherstellen und `just uninstall-fcitx5` ausführen. Falls Fcitx5 weiterhin genutzt wird, dessen Eingabemethodenprozess anschließend neu starten. Der Befehl entfernt ausschließlich das PushToDictate-Add-on und seine Beschreibung; die Fcitx5-Systempakete können für andere Anwendungen installiert bleiben.

## Beim Anmelden im Hintergrund starten

Unter **Allgemein** die Optionen **Beim Anmelden starten**, **Beim Anmelden im Hintergrund starten** und **Beim Schließen im Systembereich behalten** aktivieren. Der verwaltete Autostart-Eintrag startet die Anwendung mit `--autostart`. Nach konfiguriertem Modell und globaler Taste bleibt das Fenster beim Anmelden verborgen, sofern der Systembereich verfügbar ist. Bei nicht erreichbarem Tray oder unvollständiger Einrichtung wird das Hauptfenster angezeigt. Ein manueller Start öffnet das Fenster; bei laufender Instanz bringt er es wieder zum Vorschein. Eine zweite automatische Startanforderung lässt die bestehende Instanz im Hintergrund. Bei vorgesehener Fcitx5-Automatik wartet die Anwendung beim Start begrenzt auf den noch ladenden Eingabemethodenprozess. Der Eintrag wird beim Abschalten des Autostarts entfernt. Über den Tray-Eintrag **Beenden** lässt sich der Hintergrundprozess vollständig beenden.

## KDE-Anwendungsstarter

`just install-launcher` legt den Anwendungsmenü-Eintrag für den vorhandenen Projekt-Build im XDG-Anwendungsverzeichnis des Benutzers an. Danach **PushToDictate** im KDE-Anwendungsstarter oder in KRunner suchen und bei Bedarf an Taskleiste oder Favoriten anheften. Der Eintrag verwendet den absoluten Pfad zu `build/pushtodictate`, sodass derselbe Starter auch neu erstellte Builds öffnet. `just uninstall-launcher` entfernt ausschließlich den verwalteten Menüeintrag. Der Autostart im Hintergrund bleibt separat unter **Allgemein** einstellbar. Für den Starter sind keine Administratorrechte erforderlich.

## Other Linux distributions

Use `just diagnose` to identify the session, available development tools and
pkg-config modules. Debian package names above apply to Debian. The probe
checks runtime services independently. Qt Concurrent is part of Qt Base.
For optional Fcitx5 builds, CMake uses the module path exported by Fcitx5.
The existing manual install/remove recipes check Debian multiarch and standard
system lib64/lib directories and stop when no matching directory is found.
Check `bash tools/fcitx-addon-dir.sh` before using those optional recipes.
No system installation is needed to run the diagnostics in a working build.
