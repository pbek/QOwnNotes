# Telepítés KaOS Linux rendszerre

Van egy közösség által karbantartott `qownnotes` csomag a [KaOS közösségi csomagok](https://github.com/KaOS-Community-Packages/qownnotes) adattárban.

Telepítéséhez írja be:

```bash
kcp -i qownnotes
```

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a hiányzó Secret Service-csomagokat, majd indítsa újra az asztali munkamenetet.

KDE Plasma esetén:

```bash
sudo pacman -S kwalletmanager kwallet
```

GNOME és más Secret Service-t használó asztali környezetek esetén telepítse a `gnome-keyring`, `libsecret` és `seahorse` csomagokat a beállított csomagtárolókból.

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
