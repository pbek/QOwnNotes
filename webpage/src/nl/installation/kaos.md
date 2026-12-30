# Installatie op KaOS Linux

Er is een door de gemeenschap onderhouden pakket `qownnotes` in de opslagplaats van [KaOS Community Packages](https://github.com/KaOS-Community-Packages/qownnotes).

U kunt het installeren door te typen:

```bash
kcp -i qownnotes
```

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan de ontbrekende Secret Service-pakketten en start uw bureaubladsessie opnieuw.

Voor KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

Installeer voor GNOME en andere bureaubladomgevingen met Secret Service de pakketten `gnome-keyring`, `libsecret` en `seahorse` vanuit de ingestelde pakketbronnen.

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
