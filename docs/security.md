# Security boundaries and release status

Scope: local desktop input capture, microphone, model artifacts and output. No HTTP service, account system, remote transcript storage, web deployment or credentials are required. The user account, authorized desktop D-Bus session, downloaded/untrusted artifacts and target application are the relevant boundaries.

| Area | Risk and severity | Current control and verification |
|---|---|---|
| A01 access control | Input capture or injection beyond intended user actions, high | Standard user; desktop portal authorization. No broad evdev permissions. Actual consent, press/release, lock, revocation and target-app tests open. |
| A02 configuration | Sensitive local files accessible or stale autostart, high | Owner-only managed files and directories; autostart managed-entry marker. Actual permissions and full uninstall require target verification. |
| A03 supply chain | Malicious dependency/model parser, high | whisper.cpp verified pinned commit, model repository pinned metadata and SHA-256. Imported files are copied and parsed in separate probe process. Dependency advisory/full initial-release audit open. |
| A04 confidentiality | Transcript/audio exposure, high | Local audio, opt-in local plaintext SQLite, no diagnostic content or telemetry; clipboard history can retain user-copied content. Memory erasure is best effort; OS swap/core dumps are outside application guarantees. |
| A05 injection | Dictation executes commands or reaches password/terminal, high | No shell execution of text, fixed Ctrl+V request without Enter, editable role validation and password/terminal denial. Automatic output is opt-in after an explicitly confirmed fixed-text test, with original editable focus validation, session permission and modifier checks. Requires real target-app verification. |
| A06 design | Stale/double output and unbounded resources, high | Job IDs, cancellation, single worker, byte limits and confirmation. Core state tests pass; focus race between final validation and portal dispatch remains a platform limitation. |
| A07 authentication | Forged local privileged helper | No privileged helper implemented. Portal consent governs keyboard simulation. |
| A08 integrity | Corrupt model/install/settings, high | Size/hash checks, temporary files, QSaveFile. Model loading probe and configuration migration tests needed beyond headless checks. |
| A09 diagnostic privacy | Sensitive transcript logging, medium | Whisper logging suppressed, no transcript or raw input logging. Diagnostic status shows versions, capabilities and error information. |
| A10 exceptional conditions | Unreleased input, crashed audio or worker, high | Portal session close, timeout, cancel and fallback. Physical Bluetooth, lock, permission loss, memory pressure and repeated dictation checks open. |

Model metadata was fetched from the official `ggerganov/whisper.cpp` model repository, revision `5359861c739e955e79d9a303bcbc70fb988958b1` (MIT). Every catalog download verifies expected byte count and SHA-256 before atomic commit. HTTPS redirects are restricted to Hugging Face-controlled domains. No actual model artifact was retrieved as part of setup. Catalog variants require real inference verification before release. Local import checks integrity against its own hash; this does not authenticate the original artifact.

AT-SPI focus checks use roles and state, not field contents or window titles. Other applications can expose incomplete accessibility metadata. The explicit experimental paste request remains subject to real validation and is never automatically repeated. No blanket privilege changes were made. See `09-protokoll.md` for current evidence.


The global-shortcut adapter uses a stable application-specific KDE session token and separate request tokens. It accepts actual assigned actions reported by the authorized portal, tracks matched press/release pairs (including explicit text confirmation), discards held state on binding changes or portal loss, and closes the session on pause or lock. Configuration and diagnostic presses require no direct device access. Existing legacy KDE entries are reassigned by the user through the desktop's own dialog. A private D-Bus regression test exercises registration, late assignment, duplicate events, restoration and portal loss; physical target-device verification is still required.


Output workflow update: the automatic mode requires an explicit confirmed insertion test and current RemoteDesktop permission; its focus snapshot must remain editable and unchanged through clipboard preparation. A malformed target or an uncertain portal result never causes an automatic retry. Qt Clipboard is preferred; when KDE background ownership fails the already running Klipper service may set the intended text, and the reported value is compared only for equality. Clipboard data is not logged or restored. Users may choose preview or clipboard-only mode. A pending preview remains a single short-lived RAM entry, and repeated withheld results append visibly instead of permitting an old result to be silently inserted into a new target. Actual keyboard modifier coverage on Wayland, compositor races and target-specific accessibility remain limitations requiring a manual test.

Desktop accessibility activation uses the user-session `org.a11y.Status.IsEnabled` property after an explicit interactive opt-in. The application describes that accessible UI metadata becomes available to other applications in the session. Status queries do not enable the service, and an unavailable service or rejected activation retains preview mode. The focus-generation, protected-role and portal checks still gate paste requests. The rollback command is documented in `03-linux.md`. Verification uses a mock status service on an isolated D-Bus; external field and paste verification requires the graphical session.

## Optional Fcitx5 direct output

The add-on runs as a module in the user's Fcitx5 daemon and uses only its input context API; it requires no privileged daemon or unrestricted device access. Authorization uses a random session token in an owner-only runtime file and the exact D-Bus sender owning the PushToDictate client name. The Qt client verifies that the add-on and Fcitx5 service are in the same process, then pins the unique add-on bus owner so a replacement service does not receive a transcript. These controls distinguish the intended desktop services within the user session. A process with arbitrary access to the same user's files and desktop remains inside the local-user trust boundary.

One-use, expiring leases bind commits to the original focused input context. Focus/reset/destruction, capability, cursor and surrounding-text update events invalidate outstanding leases; surrounding text itself is never read. Only focused contexts advertising surrounding-text support or the complete preedit/formatted-preedit/unfocus-commit contract on the D-Bus frontend for a named client are eligible. Password, sensitive, terminal, disabled and unknown contexts, including Kitty, fail closed. Commit validates plaintext UTF-8 and bounds the transfer to 256 KiB. No clipboard access, synthetic key, Enter, transcript logging, implicit fallback or automatic retry occurs on this path. Pause, lock, revocation and exit close the client session. A lost or ambiguous D-Bus response is treated as an uncertain delivery and requires manual verification before another attempt. The actual field-level signaling of each desktop frontend remains subject to real hardware testing, including two fields in one browser window and protected inputs.

The background login option is limited to the application's managed autostart entry. The entry uses the current executable and an explicit `--autostart` argument; a foreign entry is preserved. Hidden startup requires a configured model, global shortcut and reachable system tray so the user retains control. A duplicate login invocation leaves the existing window state alone. Fcitx5 startup retries are bounded, require the previously approved automatic mode, and stop if that mode is revoked or the application is paused.

The optional development-build application-menu launcher uses the absolute path to the project's executable and the user-owned XDG applications directory. Installation validates the executable, escapes desktop entry field codes, atomically replaces its own managed entry and preserves a foreign entry with the same desktop ID. Removal targets only the marked entry. No root permission or new input permission is required.

## Desktop adapter review · 2026-12-20

Scope covered shortcut and lock signals, output authorization, focus continuity,
clipboard ownership, direct targets and autostart. The application links one
trusted native implementation. There is no runtime plugin search for desktop
services. The separate Fcitx5 module retains its existing D-Bus trust checks.

A regression test reproduced implicit paste selection for an unknown saved
adapter ID with a preauthorized paste service. The UI now checks the exact
supported ID on restore, resume, confirmation and paste. Unknown automatic
routes display preview without rewriting the saved preference or requesting
another permission. Adapter changes still require a fresh confirmed test.
Delivery decisions use typed results independently of translated messages.
Tests cover lost grants, stale release, protected targets, lock cleanup,
changes during copying and preservation of foreign autostart entries.
Real field detection, delivery and hardware behavior still need session tests.

## Linux component detection · 2026-12-20

The startup check reads fixed portal properties and accessibility state with
bounded timeouts and service activation disabled. It asks the session bus only
about the two Fcitx5 names and checks for an executable without running it.
Desktop names affect presentation and compatibility workarounds. They never
authorize output or select a privileged command. The UI displays plain text.
No transcript, field contents or audio enter the report. The optional module
recipes remain explicit administrative operations with restricted system paths.
No new elevated process, installer, permission grant or automatic download is
part of detection. Real GNOME lock and application focus behavior remain open.

## Linux CI

The workflow requires public repository visibility and uses only standard
GitHub-hosted Linux runners under the [GitHub Actions free usage rules](https://docs.github.com/en/billing/concepts/product-billing/github-actions).
Private or missing visibility skips the matrix. Each job has a 30-minute
timeout. No artifacts, remote caches, paid runners or secrets are configured.
This guard applies to this workflow only.

Checkout is pinned with read-only contents access and no persisted credentials.
Only tracked files enter the build context. Distribution package installation
runs as container root. Compilation and tests run as an unprivileged user
without Linux capabilities, host mounts or desktop devices. Images and package
repositories change over time, so inspect package updates when a job regresses.

## Windows preview and CI

The native adapter has no keyboard hook, elevated service
or automatic clipboard write. Opt-in WinEvent hooks count focus and foreground changes without
reading content. A one-use ticket binds the original foreground window,
control, process, thread and focus generation. For native insertion, only explicitly unmasked,
enabled native Unicode edit controls with a matching focused UI Automation
element and explicit negative IsPassword qualify. Timeouts, unsupported
metadata, disabled controls and stale tickets cannot trigger a fallback.
Session lock, pause and revocation invalidate tickets and stop monitoring.

UI Automation runs in a separate COM apartment with a 400 ms caller limit
and one outstanding probe. A delayed response has no access to dictation.
Native messages use 150 ms timeouts. A timeout does not prove non-delivery.
Windows has no atomic check-and-insert operation across processes. A control
could change state between the final check and delivery, and dishonest
providers cannot be trusted. The message addresses the original handle
instead of whichever window happens to have focus. No retries occur.
Offscreen tests cover rejected output and lock-signal cleanup. Verify actual
session delivery, microphone permissions and inherited profile ACLs on
Windows before release. Unix permission flags cannot establish Windows ACLs.

The public-only Windows job uses the standard windows-2025 runner, a
35-minute limit, read-only checkout without persisted credentials and
commit-pinned actions. MSYS2 package caching is disabled. Rolling packages
are a remaining supply-chain dependency. The Windows package uses no secrets. See the artifact controls below.

## Windows web fields

The same explicit Windows direct-output grant covers eligible browser and
Electron fields. Do not treat a host class as authorization. Check the
document ancestry, foreground window and process, full runtime ID, focus,
enabled state, writable pattern and explicit non-password status. The
worker reads field text and selection ranges only after password and
writability checks. No target text enters logs, history or persistent
storage. Clear temporary BSTRs and the assembled value on release. Memory
erasure is best effort. A transient SHA-256 digest and grapheme-safe UTF-16
offset detect changes without retaining the original value between probes.
Reject selections, inconsistent ranges and oversized values. Do not retry
when a site truncates or transforms an update.
Revalidate on acquisition, commit and before releasing text to the worker.
A timed-out probe gets no transcript. A SetValue request already in flight
may finish after timeout. Never retry automatically.

There is no atomic compare-and-set for a UI Automation value. A hostile
provider or a page changing a field during the final call remains a risk.
Once inserted, text is visible to the destination site. Never use global
input or the clipboard as a fallback. The CI fixture uses a temporary
profile, sandboxed local content and synthetic text. Its Electron runtime
is SHA-256 pinned and confined to the ephemeral Windows runner.

## Windows shortcut configuration

Capture only a single chord in the visible editor. No keyboard hook,
background recorder or elevated permission is used. Validate stored portable
names and key types before registration. Ordinary unmodified text keys and
Windows-key combinations are not eligible. Check the message ID, virtual key,
modifiers and physical key state before starting a hold. Suppress Ctrl with
right Alt to avoid treating AltGr as dictation. Ignore hotkeys during editing.
Session lock, pause and exit cancel the hold and release the binding.

The Windows job enables the temporary registration test with
`PTD_CI_HOTKEY_TEST=1`. Two hidden test windows exercise conflicting keys,
rollback and removal on the hosted runner. Ordinary local tests do not bind
these keys. Physical keyboard layout, OS-reserved keys and system-wide
effects on application shortcuts require manual verification.

The Windows overlay uses a non-activating, click-through layered window on
the ordinary desktop. It receives only status, elapsed time and level samples.
It has no input hooks or privileges. A rendering failure disables the overlay
for the session. Focus and password checks remain mandatory for direct output.

### Windows sign-in

Registration requires an explicit toggle and uses HKCU without elevation.
The executable path comes from the current process. The adapter checks the
exact REG_SZ command and terminating NUL before removal, refuses conflicts,
limits the command to 260 UTF-16 code units and verifies writes. It does not
change Windows startup approval or policy. Same-user registry writers are
inside the trust boundary. The read and update are separate operations.
Tests use a unique non-startup subkey. Verify actual sign-in and removal on
a test account before release, including a shortcut collision and missing model.

## Portable Windows build

The public Windows job stages a fresh directory from the application, a fixed
Qt plugin list, German Qt messages, license files and their UCRT64 runtime
dependencies. It never archives the checkout, settings, test fixtures or model
directory. Import resolution excludes PATH and rejects missing dependencies
and Unix emulation runtimes. Tests extract the ZIP outside the build tree and
launch with only Windows directories on PATH. The probe checks native Qt,
Schannel, SVG, SQLite, multimedia and a separate synthetic model fixture.

Push and manual runs can publish one verified ZIP up to 100 MiB for one day.
Pull requests test without uploading. This is a development artifact, unsigned
and tied to a CI run. Its checksum detects mismatches but cannot authenticate
a compromised build. Extract only to a trusted fresh folder. Verify on a clean
Windows machine and audit redistribution notices and corresponding source
availability before a public release.

### Windows paste-test target recognition

For an attached editor thread, both GUI queues must identify the same active
window and child. Capture both thread IDs and require the same process, root
window, visibility and focus generation. If a focused UI Automation element
has no native handle, CompareElements must establish identity with the element
obtained from the exact native control. A conflicting handle is rejected.
Explicit password, writable and enabled checks still apply. Rejections show
only localized category messages. The portable test page is static and has a
restrictive content security policy. Browser address bars remain excluded.

### Windows delivery confirmation

Native Edit and RichEdit check selection offsets before and after a single
write without retrieving the document. Plain Edit also checks the length
delta. A matching caret is evidence of movement, not proof of exact content.
Web fields must expose the expected UI Automation value even when initially
empty. Later changes by a site cannot be ruled out. Failed confirmation keeps
the preview and never triggers an automatic retry. A repeat grant preserves
automatic mode only for the already confirmed adapter. Switching adapters
still requires a test. Caps Lock requires Ctrl or Alt and is handled through
RegisterHotKey without changing the system lock state programmatically.

### Automatic canvas typing

The global Windows output permission also covers eligible local winit roots.
The opt-out list blocks SendInput by executable path at capture and dispatch.
Existing users with automatic mode enabled inherit this behavior. Legacy grants
are ignored. Changing the list invalidates pending targets. Moving an executable
can bypass a path exclusion. This preference is not a security boundary against
malicious local software. Volume, file ID, size, path and modification time
must stay stable within a dictation. Known terminal executables are filtered.
An opaque root can lack IsPassword. Known passwords, separately exposed children
and failed probes block this route. Internal fields may be invisible to Windows.
The final focus check cannot prevent focus changes during global input dispatch.
No automatic retry, clipboard write or Enter key is allowed. Check real editors
with disposable text and exclude sensitive applications before dictating.
