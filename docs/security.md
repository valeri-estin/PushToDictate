# Security boundaries and release status

Scope: local desktop input capture, microphone, model artifacts and output. No HTTP service, account system, remote transcript storage, web deployment or credentials are required. The user account, authorized desktop D-Bus session, downloaded/untrusted artifacts and target application are the relevant boundaries.

| Area | Risk and severity | Current control and verification |
|---|---|---|
| A01 access control | Input capture or injection beyond intended user actions, high | Standard user; desktop portal authorization. No broad evdev permissions. Actual consent, press/release, lock, revocation and target-app tests open. |
| A02 configuration | Sensitive local files accessible or stale autostart, high | Owner-only managed files and directories; autostart managed-entry marker. Actual permissions and full uninstall require target verification. |
| A03 supply chain | Malicious dependency/model parser, high | whisper.cpp verified pinned commit, model repository pinned metadata and SHA-256. Imported files are copied and parsed in separate probe process. Dependency advisory/full initial-release audit open. |
| A04 confidentiality | Transcript/audio exposure, high | Local audio, opt-in local plaintext SQLite, no diagnostic content or telemetry; clipboard history can retain user-copied content. Memory erasure is best effort; OS swap/core dumps are outside application guarantees. |
| A05 injection | Dictation executes commands or reaches password/terminal, high | No shell execution of text, fixed Ctrl+V request without Enter, editable role validation and password/terminal denial. Requires target-app verification; automatic output unavailable. |
| A06 design | Stale/double output and unbounded resources, high | Job IDs, cancellation, single worker, byte limits and confirmation. Core state tests pass; focus race between final validation and portal dispatch remains a platform limitation. |
| A07 authentication | Forged local privileged helper | No privileged helper implemented. Portal consent governs keyboard simulation. |
| A08 integrity | Corrupt model/install/settings, high | Size/hash checks, temporary files, QSaveFile. Model loading probe and configuration migration tests needed beyond headless checks. |
| A09 diagnostic privacy | Sensitive transcript logging, medium | Whisper logging suppressed, no transcript or raw input logging. Diagnostic status shows versions, capabilities and error information. |
| A10 exceptional conditions | Unreleased input, crashed audio or worker, high | Portal session close, timeout, cancel and fallback. Physical Bluetooth, lock, permission loss, memory pressure and repeated dictation checks open. |

Model metadata was fetched from the official `ggerganov/whisper.cpp` model repository, revision `5359861c739e955e79d9a303bcbc70fb988958b1` (MIT). Every catalog download verifies expected byte count and SHA-256 before atomic commit. HTTPS redirects are restricted to Hugging Face-controlled domains. No actual model artifact was retrieved as part of setup. Catalog variants require real inference verification before release. Local import checks integrity against its own hash; this does not authenticate the original artifact.

AT-SPI focus checks use roles and state, not field contents or window titles. Other applications can expose incomplete accessibility metadata. The explicit experimental paste request remains subject to real validation and is never automatically repeated. No blanket privilege changes were made. See `09-protokoll.md` for current evidence.


The global-shortcut adapter uses a stable application-specific KDE session token and separate request tokens. It accepts actual assigned actions reported by the authorized portal, tracks matched press/release pairs (including explicit text confirmation), discards held state on binding changes or portal loss, and closes the session on pause or lock. Configuration and diagnostic presses require no direct device access. Existing legacy KDE entries are reassigned by the user through the desktop's own dialog. A private D-Bus regression test exercises registration, late assignment, duplicate events, restoration and portal loss; physical target-device verification is still required.
