# Telepítse a macOS™ -ra

Töltse le a legújabb **macOS lemezképet** a [QOwnNotes Releases on GitHub webhelyről](https://github.com/pbek/QOwnNotes/releases), nyissa meg, és húzza a **QOwnNotes** alkalmazást az **alkalmazás mappájába**.

A QOwnNotes első indításához kattintson a jobb gombbal az alkalmazásra, majd válassza a **Megnyitás** lehetőséget.

A GitHubon kiadott `QOwnNotes.dmg` egy **univerzális bináris**, amely a **Qt6** használatával készült. Az univerzális bináris futtatásához legalább macOS 13 (Ventura) szükséges.

A régebbi Qt5-ös verzió `QOwnNotesQt5.dmg` néven érhető el. Ebben a verzióban a beépített frissítő nem használható, ezért az új verziókat kézzel kell letölteni.

::: warning
Ha a `QOwnNotes.app cannot be opened because the developer cannot be verified` hibaüzenetet kapja, nyissa meg a macOS **biztonsági beállításait**, és kattintson az `Open anyway` gombra.

Az alkalmazás karanténjelölését a következő terminálparanccsal is eltávolíthatja:

```bash
xattr -r -d com.apple.quarantine /Applications/QOwnNotes.app
```

:::

::: tip
Az alkalmazás a **beépített frissítőjével** frissíti magát. A legújabb verzió az alkalmazás jobb alsó sarkában látható.
:::

## Homebrew

A Homebrew 2026. szeptember 1-jén letiltotta a [hivatalos QOwnNotes cask csomagot](https://formulae.brew.sh/cask/qownnotes), mert az nem ment át a Gatekeeper ellenőrzésein. Közvetlen telepítéshez használja a fent említett GitHub-lemezképet.

A [külső Open Tap tároló](https://github.com/open-tap/homebrew-casks) olyan cask csomagot kínál, amely letölti a lemezképet a GitHubról, és a telepítés során eltávolítja a macOS karanténjelölését:

```bash
brew install --cask open-tap/casks/qownnotes
```

## Nix

A QOwnNotes a [Nix csomagkezelővel](https://wiki.nixos.org/wiki/Nix_package_manager) is telepíthető natívan macOS-en, **x86 és Apple Silicon** rendszeren; lásd: [Telepítés Nix használatával](./nix.md).

::: tip
A QOwnNotes legújabb verziójához érdemes a NixOS Unstable csatornát használni.
:::
