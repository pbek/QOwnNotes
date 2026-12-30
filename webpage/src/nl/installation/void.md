# Installatie on Void Linux

Er is een door de community gemaakt pakket voor **Void Linux** in [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes) dat op de volgende manier kan worden geïnstalleerd:

```bash
# Synchroniseer externe repository-indexbestanden en installeer QOwnNotes xbps-install -S qownnotes
```

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan de ontbrekende Secret Service-pakketten en start uw bureaubladsessie opnieuw.

Voor GNOME en andere bureaubladomgevingen die Secret Service gebruiken:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

Voor KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
