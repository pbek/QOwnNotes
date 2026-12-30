# Installatie op Funtoo Linux

Funtoo Linux heeft een automatisch gegenereerd QOwnNotes-pakket in [desktop-kit](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes) en kan op de volgende manier worden geïnstalleerd:

```bash
sudo emerge -av qownnotes
```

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
