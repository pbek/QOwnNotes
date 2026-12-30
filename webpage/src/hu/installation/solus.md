# Telepítse Solus-ra

Van egy `qownnotes` csomag, amelyet a [Solus Project](https://getsol.us/) karbantart.

Telepítéséhez írja be:

```bash
sudo eopkg install qownnotes
```

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a hiányzó Secret Service-csomagokat, majd indítsa újra az asztali munkamenetet.

GNOME és a Secret Service-t használó más asztali környezetek esetén:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

KDE Plasma esetén telepítse a KWallet támogatását a beállított csomagtárolókból.

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
