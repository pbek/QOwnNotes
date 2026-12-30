# Installatie als Flatpak

Er is een community die wordt onderhouden met Flatpak `org.qownnotes.QOwnNotes` op [Flathub](https://flathub.org/apps/details/org.qownnotes.QOwnNotes).

U kunt het installeren door te typen:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

Daarna zou je QOwnNotes moeten kunnen draaien met het commando `flatpak run org.qownnotes.QOwnNotes`.

::: tip Info
Meld problemen met het Flatpak-pakket op [ QOwnNotes Flatpak-problemen ](https://github.com/flathub/org.qownnotes.QOwnNotes/issues).
:::

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan de ontbrekende Secret Service-pakketten op het hostsysteem en start uw bureaubladsessie opnieuw.

Installeer voor GNOME en andere bureaubladomgevingen met Secret Service de pakketten `gnome-keyring`, `libsecret` en `seahorse`.

Installeer voor KDE Plasma ondersteuning voor KWallet, bijvoorbeeld `kwalletmanager`.

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
