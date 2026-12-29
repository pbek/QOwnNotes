# Installieren unter macOS™

Laden Sie das neueste **macOS-Disk-Image** von [QOwnNotes Versionen auf GitHub](https://github.com/pbek/QOwnNotes/releases) herunter. Öffnen Sie es und ziehen Sie die App **QOwnNotes** in Ihren **Anwendungsordner**.

The first time you have to right-click the application and click **Open** to open QOwnNotes.

The GitHub release `QOwnNotes.dmg` is a **universal binary**, built with **Qt6**. You need at least macOS 13 (Ventura) to run the universal binary.

The Qt5 legacy version is available as `QOwnNotesQt5.dmg`. You can't use the internal updater with this version, so you have to download new versions manually.

::: warning
If you get an error message `QOwnNotes.app cannot be opened because the developer cannot be verified` you need to visit your macOS **Security settings** and click on `Open anyway`.

To take the application out of the quarantine you can also run the following command in the terminal:

```bash
xattr -r -d com.apple.quarantine /Applications/QOwnNotes.app
```

:::

::: tip
The application uses its **internal updater** to update itself. You can see the latest version on the bottom right of the application.
:::

## Homebrew

Homebrew hat das [offizielle QOwnNotes-Cask](https://formulae.brew.sh/cask/qownnotes) am 1. September 2026 deaktiviert, weil es die Gatekeeper-Prüfung nicht bestanden hat. Verwenden Sie für die direkte Installation das oben verlinkte Disk-Image von GitHub.

Das [Drittanbieter-Repository Open Tap](https://github.com/open-tap/homebrew-casks) bietet ein Cask an, das das Disk-Image von GitHub herunterlädt und bei der Installation die macOS-Quarantänemarkierung entfernt:

```bash
brew install --cask open-tap/casks/qownnotes
```

## Nix

You can also install QOwnNotes with the [Nix package manager](https://wiki.nixos.org/wiki/Nix_package_manager) under macOS natively on **x86 and Apple Silicon**, see [Install via Nix](./nix.md).

::: tip
Best use the NixOS Unstable channel to get the latest version of QOwnNotes!
:::
