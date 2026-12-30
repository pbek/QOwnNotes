# Installa su Funtoo Linux

Funtoo Linux ha un pacchetto QOwnNotes auto-generato nel [desktop-kit](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes) e può essere installato nel modo seguente:

```bash
sudo emerge -av qownnotes
```

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

Per KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
