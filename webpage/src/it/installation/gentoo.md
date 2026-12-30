# Installa su Gentoo Linux

Aggiungi il repository QOwnNotes con il seguente comando (vedi [eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository)).

```bash
sudo eselect repository enable qownnotes-overlay
```

Quindi puoi installare QOwnNotes nel solito modo.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[QOwnNotes overlay su GitHub](https://github.com/qownnotes/gentoo-overlay/)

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
