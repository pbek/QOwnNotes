# Installatie op Gentoo Linux

Voeg de QOwnNotes-repository toe met het volgende commando (zie [eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository)).

```bash
sudo eselect repository enable qownnotes-overlay
```

Vervolgens kunt u QOwnNotes op de gebruikelijke manier installeren.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[QOwnNotes-overlay op GitHub](https://github.com/qownnotes/gentoo-overlay/)

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan de ontbrekende Secret Service-pakketten en start uw bureaubladsessie opnieuw.

Voor GNOME en andere bureaubladomgevingen die Secret Service gebruiken:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

Voor KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
