# Installatie op Slackware Linux

## Slackware 15.0

Installeer eerst [Qt 6 van SlackBuilds.org](https://slackbuilds.org/repository/15.0/libraries/qt6/), inclusief de vereiste afhankelijkheden.

Haal daarna de SlackBuilds-repository van QOwnNotes op en bouw de toepassing.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

Daarna kunt u het gegenereerde pakket installeren met `installpkg`.

[QOwnNotes Slackbuild op GitHub](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan een implementatie van Secret Service en start uw bureaubladsessie opnieuw.

Installeer voor GNOME en andere bureaubladomgevingen met Secret Service de pakketten `gnome-keyring`, `libsecret` en `seahorse` uit de Slackware-pakketbronnen of via SlackBuilds.

Installeer voor KDE Plasma ondersteuning voor KWallet, bijvoorbeeld `kwalletmanager`.

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
