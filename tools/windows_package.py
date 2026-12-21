"""Build and smoke-test a Windows x64 archive from the UCRT64 toolchain."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

PLUGINS = (
    "platforms/qwindows.dll",
    "styles/qmodernwindowsstyle.dll",
    "multimedia/windowsmediaplugin.dll",
    "sqldrivers/qsqlite.dll",
    "tls/qschannelbackend.dll",
    "iconengines/qsvgicon.dll",
    "imageformats/qsvg.dll",
)
NAME = "PushToDictate-Windows-x64"


def clean_env(env):
    isolated = {k: v for k, v in env.items()
                if k.upper() in {"SYSTEMROOT", "WINDIR", "TEMP", "TMP", "USERPROFILE",
                                 "LOCALAPPDATA", "APPDATA", "PROGRAMDATA", "COMSPEC"}}
    system = next(v for k, v in isolated.items() if k.upper() == "SYSTEMROOT")
    isolated["PATH"] = str(Path(system) / "System32") + ";" + system
    return isolated


def dependencies(seeds, binaries, system, imports):
    """Follow PE imports without searching the checkout, PATH or user profile."""
    pending = list(seeds)
    found = set()
    while pending:
        for name in imports(pending.pop()):
            if not re.fullmatch(r"[a-zA-Z0-9_+.-]+\.dll", name, re.I) or name.lower().startswith(("msys-", "cygwin")):
                raise RuntimeError(f"Unexpected PE import: {name}")
            if name.lower().startswith(("api-ms-", "ext-ms-")):
                continue
            dll = binaries / name
            if dll.is_file():
                if dll not in found:
                    found.add(dll)
                    pending.append(dll)
            elif not (system / name).is_file():
                raise RuntimeError(f"Missing DLL: {name}")
    return found


def output(*args):
    return subprocess.check_output(args, encoding="utf-8", errors="replace").strip()


def licenses(prefix, files, dest):
    pacman = prefix.parent / "usr/bin/pacman.exe"
    paths = ["/ucrt64/" + p.resolve().relative_to(prefix).as_posix() for p in files]
    packages = sorted(set(output(pacman, "-Qqo", *paths).splitlines()))
    if not packages or not all(p.startswith("mingw-w64-ucrt-x86_64-") for p in packages):
        raise RuntimeError("Unexpected runtime package owner")
    dest.mkdir()
    shutil.copyfile("build/_deps/whisper-src/LICENSE", dest / "whisper.cpp.txt")
    revision = output("git", "rev-parse", "HEAD")
    (dest / "sources.txt").write_text(
        f"https://github.com/valeri-estin/PushToDictate/tree/{revision}\n"
        "https://github.com/ggml-org/whisper.cpp/tree/a8d002cfd879315632a579e73f0148d06959de36\n"
        "https://github.com/msys2/MINGW-packages\n"
        "https://repo.msys2.org/mingw/sources/\n\n" + output(pacman, "-Q", *packages) + "\n",
        encoding="utf-8")
    for line in output(pacman, "-Ql", *packages).splitlines():
        _, _, path = line.partition(" ")
        if path.startswith("/ucrt64/share/licenses/") and not path.endswith("/"):
            src = prefix.parent / path.lstrip("/")
            target = dest / src.relative_to(prefix / "share/licenses")
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src, target)


def build(stage, prefix):
    binaries = prefix / "bin"
    exe = stage / "PushToDictate.exe"
    shutil.copyfile("build/pushtodictate.exe", exe)
    subprocess.run([binaries / "strip.exe", "--strip-debug", exe], check=True)
    plugins = [prefix / "share/qt6/plugins" / p for p in PLUGINS]
    for src, relative in zip(plugins, PLUGINS):
        target = stage / "plugins" / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, target)
    (stage / "qt.conf").write_text("[Paths]\nPrefix=.\nPlugins=plugins\n", encoding="ascii")

    translation = prefix / "share/qt6/translations/qtbase_de.qm"
    (stage / "translations").mkdir()
    shutil.copyfile(translation, stage / "translations" / translation.name)

    def imports(path):
        data = output(binaries / "objdump.exe", "-p", path)
        if "pei-x86-64" not in data:
            raise RuntimeError(f"Expected Windows x64 binary: {path.name}")
        return re.findall(r"DLL Name:\s*(\S+)", data)

    dlls = dependencies([exe, *plugins], binaries, Path(os.environ["SystemRoot"]) / "System32", imports)
    for dll in dlls:
        shutil.copyfile(dll, stage / dll.name)
    licenses(prefix, [translation, *plugins, *sorted(dlls)], stage / "licenses")
    shutil.copyfile("LICENSE", stage / "LICENSE.txt")
    shutil.copyfile("packaging/windows/README.txt", stage / "README.txt")
    shutil.copyfile("packaging/windows/Paste-test.html", stage / "Paste-test.html")


def main():
    if os.name != "nt" or os.getenv("MSYSTEM") != "UCRT64":
        sys.exit("Run just windows-package in the MSYS2 UCRT64 shell.")
    prefix = Path(sys.executable).resolve().parent.parent
    if prefix.name.lower() != "ucrt64":
        sys.exit("Use the native UCRT64 Python interpreter.")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        stage = root / NAME
        stage.mkdir()
        build(stage, prefix)
        archive = root / (NAME + ".zip")
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
            for file in sorted(stage.rglob("*")):
                if file.is_file():
                    bundle.write(file, file.relative_to(root))
        if archive.stat().st_size > 100 * 1024 * 1024:
            raise RuntimeError("Archive exceeds the 100 MiB CI budget")
        extracted = root / "Portable Prüfung"
        with zipfile.ZipFile(archive) as bundle:
            bundle.extractall(extracted)
        exe = extracted / NAME / "PushToDictate.exe"
        fixture = Path("build/_deps/whisper-src/models/for-tests-ggml-tiny.bin")
        shutil.copyfile(fixture, extracted / "fixture.bin")
        for args in (["--probe-package"], ["--probe-model", "fixture.bin"]):
            subprocess.run([exe, *args], cwd=extracted, env=clean_env(os.environ), check=True, timeout=60)
        # Exercise the real window only on the disposable runner, never a developer's profile.
        if os.getenv("GITHUB_ACTIONS") == "true" and os.getenv("PTD_PACKAGE_RUNNER") == "github-hosted":
            subprocess.run([exe, "--screenshot", "window.png"], cwd=extracted,
                           env=clean_env(os.environ), check=True, timeout=60)
            if not (extracted / "window.png").read_bytes().startswith(b"\x89PNG"):
                raise RuntimeError("The extracted application did not render its main window")
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        shutil.copyfile(archive, Path("build") / archive.name)
        print(f"Verified {archive.name} ({archive.stat().st_size} bytes), SHA-256 {digest}")


if __name__ == "__main__":
    main()
