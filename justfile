set quiet
[private]
default: help
# List available commands.
help:
    just --list
# Configure and build the native application.
build:
    cmake --preset dev
    cmake --build build --parallel 2
# Run the application.
dev: build
    ./build/pushtodictate
# Run headless tests using the configured native build.
test:
    ctest --test-dir build --output-on-failure -L headless --no-tests=error
# Run the platform-independent tests without Qt development libraries.
core-test:
    mkdir -p build-core
    c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -Isrc/core src/core/controller.cpp src/core/language.cpp tests/unit/core_test.cpp -o build-core/core_test
    ./build-core/core_test
# Build and run all registered headless tests.
check: build test
# Print read-only system diagnostics.
diagnose:
    bash tools/diagnose.sh
# Check source formatting (requires clang-format).
lint:
    find src tests -type f \( -name '*.cpp' -o -name '*.h' \) -print0 | xargs -0 clang-format --dry-run --Werror
# Format source files.
format:
    find src tests -type f \( -name '*.cpp' -o -name '*.h' \) -print0 | xargs -0 clang-format -i
# Install the native application under the current user's home directory.
install: build
    cmake --install build --prefix "$HOME/.local" --component app
# Add an application-menu launcher for the current project build.
install-launcher:
    bash tools/desktop-launcher.sh build/pushtodictate packaging/dev.estin.PushToDictate.desktop
# Remove the managed application-menu launcher.
uninstall-launcher:
    bash tools/desktop-launcher.sh --remove
# Install the already built Fcitx5 add-on (administrator password required).
install-fcitx5:
    test -s build/libpushtodictate-fcitx5.so || { echo 'Build the Fcitx5 add-on with just build first.'; exit 1; }
    dir=$(bash tools/fcitx-addon-dir.sh) && sudo install -Dm755 build/libpushtodictate-fcitx5.so "$dir/libpushtodictate-fcitx5.so"
    sudo install -Dm644 src/platform/linux/fcitx/pushtodictate.conf /usr/share/fcitx5/addon/pushtodictate.conf
    dir=$(bash tools/fcitx-addon-dir.sh) && cmp -s build/libpushtodictate-fcitx5.so "$dir/libpushtodictate-fcitx5.so" || { echo 'Installed Fcitx5 add-on differs from the current build.'; exit 1; }
    echo 'Current Fcitx5 add-on installed and verified. Restart Fcitx5 through your desktop settings.'
# Remove only the installed PushToDictate Fcitx5 add-on.
uninstall-fcitx5:
    dir=$(bash tools/fcitx-addon-dir.sh) && sudo rm -f "$dir/libpushtodictate-fcitx5.so" /usr/share/fcitx5/addon/pushtodictate.conf
# Remove only this project's installed binary and desktop entry.
uninstall:
    rm -f "$HOME/.local/bin/pushtodictate" "$HOME/.local/share/applications/dev.estin.PushToDictate.desktop"

# Build the shared UI with test services and no native desktop integration.
platform-test:
    cmake -S . -B build-platform -G Ninja -DPTD_PLATFORM_TEST_ONLY=ON -DBUILD_TESTING=ON
    cmake --build build-platform --parallel 2 --target platform_test
    ctest --test-dir build-platform --output-on-failure -L platform --no-tests=error

# Exercise direct web output in a disposable Windows Chromium session.
windows-browser-test $browser: build
    ./build/windows_browser_test.exe "$browser"

# Test the Windows archive dependency and environment policies without Qt.
windows-package-test:
    python3 -B tools/test_windows_package.py

# Build and verify the standalone x64 ZIP in the MSYS2 UCRT64 shell.
windows-package: build windows-package-test
    /ucrt64/bin/python.exe -B tools/windows_package.py
