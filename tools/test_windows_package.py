import tempfile
import unittest
from pathlib import Path
from windows_package import dependencies, clean_env


class PackageTests(unittest.TestCase):
    def test_only_transitive_runtime_dlls(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            system = root / "System32"
            system.mkdir()
            (system / "kernel32.dll").touch()
            for name in ("qt.dll", "gcc.dll", "unused.dll"):
                (root / name).touch()
            imports = {"app.exe": ["qt.dll", "kernel32.dll"],
                       "qt.dll": ["gcc.dll"], "gcc.dll": ["qt.dll", "api-ms-win-core-test.dll"]}
            found = dependencies([root / "app.exe"], root, system, lambda path: imports[path.name])
            self.assertEqual({p.name for p in found}, {"qt.dll", "gcc.dll"})

    def test_missing_and_unsafe_imports_fail(self):
        for name in ("missing.dll", "../outside.dll", "C:\\bad.dll", "msys-2.0.dll"):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                (root / "msys-2.0.dll").touch()
                with self.assertRaises(RuntimeError):
                    dependencies([root / "app.exe"], root, root, lambda path: [name])

    def test_isolated_launch(self):
        env = clean_env({"Path": "dev", "QT_PLUGIN_PATH": "dev", "QML_IMPORT_PATH": "dev",
                         "MSYSTEM": "UCRT64", "SystemRoot": "Windows", "TEMP": "tmp"})
        self.assertNotIn("dev", env.values())
        self.assertNotIn("MSYSTEM", env)
        self.assertEqual(env["TEMP"], "tmp")


if __name__ == "__main__":
    unittest.main()
