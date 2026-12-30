# Installa usando Nix

You can install QOwnNotes with the [Nix package manager](https://nixos.org/download/) on [NixOS](https://nixos.org/), other **Linux** distributions, **macOS** and **Windows**. The package name is [qownnotes](https://search.nixos.org/packages?channel=unstable&show=qownnotes).

::: tip
Best use the NixOS Unstable channel to get the latest version of QOwnNotes!
:::

The package is built with Qt6, uses the system botan3 library and libgit2 and provides shell integration for fish and bash.

Guarda [QOwnNotes su nix](https://search.nixos.org/packages?channel=unstable&show=qownnotes) per ulteriori informazioni.

Afterward you should be able to run QOwnNotes with the command `qownnotes` or `QOwnNotes`.

## Run directly from GitHub

With Nix flakes enabled, you can build and run the repository version directly:

```bash
nix run github:pbek/qownnotes
```

The flake automatically fetches the required Git submodules at the same repository revision. For a local checkout, initialize the submodules and include them explicitly:

```bash
git submodule update --init --recursive
nix run '.?submodules=1'
```

::: tip
Anche il gestore degli snippet della linea di comandi [qc](https://github.com/qownnotes/qc) di QOwnNotes può essere installato con lo [Store di Nix](https://search.nixos.org/packages?channel=unstable&show=qc).

You can use `nix-shell -p qc --run "qc exec"` to try it out.
:::

::: tip
Info
On **macOS** the package works natively on **x86 and Apple Silicon**!
:::

::: tip
If QOwnNotes logs `Could not write secret to keychain` on Linux, install a Secret Service implementation and restart your desktop session.

For GNOME and other Secret Service based desktops, add packages such as `gnome-keyring`, `libsecret` and `seahorse` to your environment.

For KDE Plasma, add KWallet support such as `kdePackages.kwalletmanager` and `kdePackages.kwallet`.

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
