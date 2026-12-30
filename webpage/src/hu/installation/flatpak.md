# Telepítés Flatpak néven

Van egy közösség által fenntartott Flatpak a `org.qownnotes.QOwnNotes`on és a [ Flathub ](https://flathub.org/apps/details/org.qownnotes.QOwnNotes)on.

Telepítéséhez írja be:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

Ezután a `flatpak run org.qownnotes.QOwnNotes` paranccsal indíthatja el a QOwnNotes alkalmazást.

::: tip
Információ A Flatpak-csomaggal kapcsolatos hibákat a [QOwnNotes Flatpak hibajegyei](https://github.com/flathub/org.qownnotes.QOwnNotes/issues) között jelentse.
:::

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a hiányzó Secret Service-csomagokat a gazdarendszerre, majd indítsa újra az asztali munkamenetet.

GNOME és más Secret Service-t használó asztali környezetek esetén telepítse a `gnome-keyring`, `libsecret` és `seahorse` csomagokat.

KDE Plasma esetén telepítse a KWallet támogatását, például a `kwalletmanager` csomagot.

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
