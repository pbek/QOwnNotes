# Telepítse Funtoo Linuxra

A Funtoo Linux automatikusan generált QOwnNotes csomagot tartalmaz az [desktop-kitben](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes), és a következő módon telepíthető:

```bash
sudo emerge -av qownnotes
```

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a hiányzó Secret Service-csomagokat, majd indítsa újra az asztali munkamenetet.

GNOME és a Secret Service-t használó más asztali környezetek esetén:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

KDE Plasma esetén:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
