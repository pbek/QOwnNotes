# Installatie op Solus

Er is een ` qownnotes ` -pakket dat wordt onderhouden door het [ Solus-project ](https://getsol.us/).

U kunt het installeren door te typen:

```bash
sudo eopkg install qownnotes
```

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan de ontbrekende Secret Service-pakketten en start uw bureaubladsessie opnieuw.

Voor GNOME en andere bureaubladomgevingen die Secret Service gebruiken:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

Installeer voor KDE Plasma ondersteuning voor KWallet vanuit de ingestelde pakketbronnen.

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
