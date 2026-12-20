# PushToDictate

Native Linux desktop application for Debian 13, KDE Plasma and Wayland. Follow the German product specification under `docs/`, including the HTML visual reference. The interface defaults to English with a German option. Keep resources/en.json in sync with German tr() strings. Use C++20, Qt 6 Widgets, CMake, CTest and the pinned whisper.cpp library. Run common workflows through `just`. Never use elevated permissions for the main application. Do not modify system input permissions or install a remapper automatically. Test device integration deliberately, retain the safe preview fallback and record evidence in `docs/09-protokoll.md`. Do not log dictation content or audio. Do not download models implicitly. Record architecture decisions in `docs/decisions/`.

Keep application and UI code independent of native desktop APIs. Add native
integrations behind the contracts in src/platform/interfaces and select one
factory at build time. Run `just platform-test` as well as `just core-test`,
`just check` and `just lint`. Preserve the Debian KDE reference path and stable
adapter IDs. See docs/decisions/0002-platform-services.md for adapter requirements.
