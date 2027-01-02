# Use `just <recipe>` to run a recipe
# https://just.systems/man/en/

import ".shared/common.just"

# By default, run the `--list` command
default:
    @just --list

# Variables

transferDir := `if [ -d "$HOME/NextcloudPrivate/Transfer" ]; then echo "$HOME/NextcloudPrivate/Transfer"; else echo "$HOME/Nextcloud/Transfer"; fi`
sourceBuildDir := "build-QOwnNotes"
sourceBuildTestDir := "build-tests-QOwnNotes"
nixBuildPackage := `if [ "$(uname)" = Linux ]; then echo qownnotes-qt6-kde; else echo qownnotes-qt6; fi`
# Read current submodule files instead of reusing Nix's cached Git source snapshot.
nixBuildFlake := "path:" + justfile_directory()

# Aliases

alias fix-linting := clang-format
alias linter-fix := clang-format
alias fix-cmake-format := cmake-format-fix
alias trace-process := process-trace
alias test := src-test
alias build := nix-build
alias download-translations := translations-download

# Build the Docker compose images for build systems
[group('build-systems')]
build-systems-docker-build:
    cd build-systems && docker compose build

# Build the translations
[group('translations')]
translations-build:
    lrelease src/QOwnNotes.pro

# Download the translations from Crowdin
[group('translations')]
translations-download: translations-changelog
    ./scripts/download_translations.sh

# Generate a changelog line for recent Crowdin translation contributions
[group('translations')]
translations-changelog args='':
    python3 ./scripts/crowdin_translation_changelog.py {{ args }}

# Upload the translations to Crowdin
[group('translations')]
translations-upload:
    crowdin upload

# Update the English source translation file with CMake
[group('translations')]
translations-update-files:
    ./scripts/update-translations.sh

# Build the application for nix with KDE integration (Linux), or plain Qt6 (macOS)
[group('nix')]
nix-build:
    nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}'

# Build the application for nix with QLITEHTML support
[group('nix')]
nix-build-qlitehtml:
    nix build '{{ nixBuildFlake }}#qownnotes-qt6-qlitehtml'

# Build the application for nix for aaarch64 (throws errors while building Qt6)
[group('nix')]
nix-build-aarch64:
    nix-build -E '((import <nixpkgs> {}).pkgsCross.aarch64-multiplatform.qt6Packages.callPackage (import ./default.nix) { })'

# Build the application with cmake and Qt5 for nix
[group('nix')]
nix-build-cmake-qt5:
    nix-build -E 'let pkgs = import <nixpkgs> {}; in pkgs.libsForQt5.callPackage (import ./build-systems/nix/default-cmake-qt5.nix) { }'

# Build the application with Qt5 for nix
[group('nix')]
nix-build-qt5:
    nix build '{{ nixBuildFlake }}#qownnotes-qt5'

# Build the application with Qt 5.15.3 for nix
[group('nix')]
nix-build-qt5153:
    nix build '{{ nixBuildFlake }}#qownnotes-qt5153'

# Force a rebuild of the application with Qt5 for nix
[group('nix')]
nix-build-qt5-force:
    nix build '{{ nixBuildFlake }}#qownnotes-qt5' --rebuild

# Force a rebuild of the application with Qt 5.15.3 for nix
[group('nix')]
nix-build-qt5153-force:
    nix build '{{ nixBuildFlake }}#qownnotes-qt5153' --rebuild

# Build the application with Qt 6.9 for nix
[group('nix')]
nix-build-qt69 args='':
    nix build '{{ nixBuildFlake }}#qownnotes-qt69' {{ args }}

# Build the application with Qt6 for nix with a trace
[group('nix')]
nix-build-trace:
    nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}' --show-trace

# Force a rebuild of the application with Qt6 for nix
[group('nix')]
nix-build-force:
    nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}' --rebuild

# Do a full nix build and store its build directory as checkpoint for "just nix-build-incremental"
[group('nix')]
nix-build-checkpoint:
    nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}-checkpoint' --out-link .nix-checkpoint

# Build the application for nix, but only recompile the sources changed since the last checkpoint
[group('nix')]
nix-build-incremental:
    test -e .nix-checkpoint || just nix-build-checkpoint
    QON_NIX_CHECKPOINT="$(readlink -f .nix-checkpoint)" nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}-incremental' --impure

# Run the built application for nix
[group('nix')]
nix-run:
    ./result/bin/QOwnNotes --session test

# Capture demo windows on the current Plasma desktop using its actual theme
[group('screenshots')]
screenshots *args:
    python3 ./scripts/screenshots.py {{ args }}

# Publish reviewed carousel screenshots, panel screenshots, and built-in layout previews
[group('screenshots')]
screenshots-publish capture_dir="":
    python3 ./scripts/screenshots.py --publish {{ capture_dir }}

# Capture screenshots in an isolated Plasma VM (QON_SCREENSHOT_MODE=panels or a list of panel presets)
[group('screenshots')]
screenshots-vm *args:
    #!/usr/bin/env bash
    set -euo pipefail
    if [[ ! -r /dev/kvm || ! -w /dev/kvm ]]; then
        echo "Screenshot VMs require Linux with access to /dev/kvm." >&2
        exit 1
    fi
    stamp=$(date +%Y%m%d-%H%M%S-%N)
    result=$(QON_SCREENSHOT_RUN="$stamp" nix build '{{ nixBuildFlake }}#checks.x86_64-linux.screenshots' --impure --no-link --print-out-paths -L {{ args }})
    output="build-screenshots/$stamp-vm"
    mkdir -p build-screenshots
    cp -R "$result/screenshots" "$output"
    chmod -R u+w "$output"
    echo "VM screenshots: $output"
    echo "Capture log: $result/capture.log"

# Open the screenshot VM driver for debugging without replacing the application's result link
[group('screenshots')]
screenshots-vm-interactive:
    #!/usr/bin/env bash
    set -euo pipefail
    driver=$(nix build '{{ nixBuildFlake }}#checks.x86_64-linux.screenshots.driverInteractive' --no-link --print-out-paths -L)
    echo "Run start_all() to boot Plasma, or test_script() to capture screenshots."
    "$driver/bin/nixos-test-driver"

# Resolve the host's nixpkgs to a direct reference before overriding the flake input.
# Set QON_NIXPKGS_FLAKE if the registry's nixpkgs does not match the desktop.
[private]
nix-system-nixpkgs:
    #!/usr/bin/env bash
    set -euo pipefail
    metadata=$(nix flake metadata --json --no-write-lock-file "${QON_NIXPKGS_FLAKE:-nixpkgs}")
    NIXPKGS_METADATA="$metadata" nix eval --impure --raw --expr '(builtins.fromJSON (builtins.getEnv "NIXPKGS_METADATA")).url'

# Build with the host's nixpkgs so Qt plugins like the KDE Plasma platform theme can load
[group('nix')]
nix-build-system:
    #!/usr/bin/env bash
    set -euo pipefail
    nixpkgsUrl=$(just nix-system-nixpkgs)
    nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}' --override-input nixpkgs "$nixpkgsUrl" --no-write-lock-file

# Build and run the application with the host's nixpkgs
[group('nix')]
nix-build-run: nix-build-system nix-run

# Incrementally build and run the application with the host's nixpkgs.
# Rebuild the checkpoint when nixpkgs changes so object files built against a
# different Qt version are not reused.
[group('nix')]
nix-build-incremental-run:
    #!/usr/bin/env bash
    set -euo pipefail
    nixpkgsUrl=$(just nix-system-nixpkgs)
    nixpkgsHash=$(NIXPKGS_URL="$nixpkgsUrl" nix eval --impure --raw --expr 'builtins.substring 0 16 (builtins.hashString "sha256" (builtins.getFlake (builtins.getEnv "NIXPKGS_URL")).narHash)')
    checkpoint=".nix-checkpoint-system-${nixpkgsHash}"
    flakeArgs=(--override-input nixpkgs "$nixpkgsUrl" --no-write-lock-file)
    if [ ! -e "${checkpoint}" ]; then
        # Remove checkpoints of older system nixpkgs, so they can be garbage collected
        rm -f .nix-checkpoint-system-*
        nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}-checkpoint' "${flakeArgs[@]}" --out-link "${checkpoint}"
    fi
    QON_NIX_CHECKPOINT="$(readlink -f "${checkpoint}")" nix build '{{ nixBuildFlake }}#{{ nixBuildPackage }}-incremental' "${flakeArgs[@]}" --impure
    just nix-run

# Open the breeze icons folder
[group('nix')]
open-breeze-icons:
    xdg-open /run/current-system/sw/share/icons/breeze

# Build the application direclty from the source
[group('src-build')]
src-build:
    qmake --version
    mkdir -p {{ sourceBuildDir }}; cd {{ sourceBuildDir }} && qmake "CONFIG+=debug USE_SYSTEM_BOTAN=1" ../src/QOwnNotes.pro CONFIG+=DEV_MODE && make -j$(nproc)

# Build with CMake and KDE integration (Linux, e.g. inside nix develop)
[group('src-build')]
src-build-kde:
    cmake -S src -B build-QOwnNotes-kde -DQON_QT6_BUILD=ON -DQON_KDE_INTEGRATION=ON -DBUILD_WITH_SYSTEM_BOTAN=ON -DDEV_MODE=ON -DCMAKE_BUILD_TYPE=Debug
    cmake --build build-QOwnNotes-kde --parallel $(nproc)

# Build the application direclty from the source
[group('src-build')]
src-build-internal-botan:
    qmake --version
    mkdir -p {{ sourceBuildDir }}; cd {{ sourceBuildDir }} && qmake "CONFIG+=debug" ../src/QOwnNotes.pro CONFIG+=DEV_MODE && make -j$(nproc)

# Build and run the unit tests with CMake
[group('src-build')]
src-test:
    # Start with a clean build directory, a failed run may leave a stale CMake cache
    # behind, that points to Qt paths that no longer exist
    rm -rf {{ sourceBuildTestDir }}
    cmake -S tests -B {{ sourceBuildTestDir }} -DCMAKE_BUILD_TYPE=Debug
    cmake --build {{ sourceBuildTestDir }} --parallel $(nproc)
    {{ sourceBuildTestDir }}/bin/tests -platform minimal
    rm -rf {{ sourceBuildTestDir }}

# Clean the build directory
[group('src-build')]
src-clean:
    rm -rf {{ sourceBuildDir }}

# Run the built application
[group('src-build')]
src-run:
    #!/usr/bin/env bash
    set -e
    platform=$(uname)
    if [[ "$platform" == Darwin ]]; then
        exec ./{{ sourceBuildDir }}/QOwnNotes.app/Contents/MacOS/QOwnNotes
    fi
    # On Nix, Qt SVG plugins live outside QtBase and the desktop's Qt may be newer.
    if [[ "$platform" == Linux ]] && qt_version=$(qmake -query QT_VERSION 2>/dev/null) &&
        svg_prefix=$(pkg-config --variable=prefix "Qt${qt_version%%.*}Svg" 2>/dev/null) &&
        [[ -n "$svg_prefix" ]]; then
        qt_prefix=$(qmake -query QT_INSTALL_PREFIX)
        qt_plugins=$(qmake -query QT_INSTALL_PLUGINS)
        if [[ "$qt_plugins" == "$qt_prefix/"* ]]; then
            svg_plugins="$svg_prefix/${qt_plugins#"$qt_prefix"/}"
            if [[ -f "$svg_plugins/iconengines/libqsvgicon.so" ]]; then
                export QT_PLUGIN_PATH="$svg_plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
            fi
        fi
    fi
    exec ./{{ sourceBuildDir }}/QOwnNotes

# Build and run the application
[group('src-build')]
src-build-run: src-build src-run

# Do a clang format on the project
[group('linter')]
clang-format:
    ./scripts/clang-format-project.sh

# Fix formatting of the source CMake file
[group('linter')]
cmake-format-fix:
    cmake-format -i src/CMakeLists.txt

# Check links in the markdown files
[group('linter')]
link-check:
    nix-shell -p lychee --run "lychee './**/*.md'"

# Apply a git patch to the project
[group('patches')]
git-apply-qownnotes-patch:
    git apply {{ transferDir }}/qownnotes.patch

# Apply a git patch to qmarkdowntextedit
[group('patches')]
git-apply-qmarkdowntextedit-patch:
    cd ./src/libraries/qmarkdowntextedit && git apply {{ transferDir }}/qmarkdowntextedit.patch

# Apply a git patch to qhotkey
[group('patches')]
git-apply-qhotkey-patch:
    cd ./src/libraries/qhotkey && git apply {{ transferDir }}/qhotkey.patch

# Apply a git patch to piwiktracker
[group('patches')]
git-apply-piwiktracker-patch:
    cd ./src/libraries/piwiktracker && git apply {{ transferDir }}/piwiktracker.patch

# Apply a git patch to qttoolbareditor
[group('patches')]
git-apply-qttoolbareditor-patch:
    cd ./src/libraries/qttoolbareditor && git apply {{ transferDir }}/qttoolbareditor.patch

# Create git patches for the project and some libraries
[group('patches')]
git-create-patches:
    @echo "transferDir: {{ transferDir }}"
    git diff --no-ext-diff --staged --binary > {{ transferDir }}/qownnotes.patch
    cd src/libraries/qmarkdowntextedit && git diff --no-ext-diff --staged --binary > {{ transferDir }}/qmarkdowntextedit.patch
    cd src/libraries/qhotkey && git diff --no-ext-diff --staged --binary > {{ transferDir }}/qhotkey.patch
    cd src/libraries/piwiktracker && git diff --no-ext-diff --staged  --binary > {{ transferDir }}/piwiktracker.patch
    cd src/libraries/qttoolbareditor && git diff --no-ext-diff --staged  --binary > {{ transferDir }}/qttoolbareditor.patch
    ls -l1t {{ transferDir }} | head -6

# Open the Crowdin webpage
[group('translations')]
open-crowdin-webpage:
    xdg-open https://crowdin.com/project/qownnotes/activity-stream

# Fix the settings.ui file after QtCreator has destroyed it
[group('linter')]
fix-settings-ui-file:
    ./scripts/fix-settings-ui-file.sh

# Attach to the QOwnNotes process with lurk
[group('debug')]
process-trace:
    nix-shell -p lurk --run "sudo lurk --attach `procs QOwnNotes | fzf --height 40% --layout reverse | awk '{print $1}'`"

# Generate the icons for the whole project based on icons/icon.svg and icons/icon-dark.svg
[group('icons')]
generate-icons:
    cd icons &&./generate-icons.sh

# Generate the SNAP_TOKEN_GH token for the snap GitHub release action (see https://github.com/canonical/action-publish)
[group('snap')]
snap-generate-token:
    gum confirm "Generate a Snap Store token for qownnotes?" && cd build-systems && docker compose run --rm releaser snapcraft export-login --snaps=qownnotes --acls package_access,package_push,package_update,package_release -

# Run a GitHub workflow
[group('linter')]
run-github-workflow args='format-check':
    nix-shell -p act --run "act -j {{ args }}"

# Build botan3 amalgamation
[group('maintenance')]
build-botan3-amalgamation:
    nix-build -E 'with import <nixpkgs> {}; callPackage ./scripts/botan3-amalgamation.nix {}'

# Run the VM tests
[group('tests')]
vm-test:
    nix build .?submodules=1#checks.x86_64-linux.qownnotes -L --no-link

# Run the interactive VM test
[group('tests')]
vm-test-interactive:
    nix build .?submodules=1#checks.x86_64-linux.qownnotes.driverInteractive
    echo "To interact with the test VM, run: start_all()"
    ./result/bin/nixos-test-driver

# Build the application with Qt6 for nix with submodules
[group('nix')]
nix-build-qt6:
    nix build '.?submodules=1#qownnotes-qt6'

# Build the application with Qt6 for nix with submodules and QLITEHTML support
[group('nix')]
nix-build-qt6-qlitehtml:
    nix build '.?submodules=1#qownnotes-qt6-qlitehtml'

# Force a rebuild of the application with Qt6 (submodules, new FORCE_REBUILD tag)
[group('nix')]
nix-build-qt6-force:
    FORCE_REBUILD=$(date +%s) nix build '.?submodules=1#qownnotes-qt6' --impure --rebuild

# Force a rebuild of the application with Qt6 and QLITEHTML (submodules, new FORCE_REBUILD tag)
[group('nix')]
nix-build-qt6-qlitehtml-force:
    FORCE_REBUILD=$(date +%s) nix build '.?submodules=1#qownnotes-qt6-qlitehtml' --impure --rebuild
