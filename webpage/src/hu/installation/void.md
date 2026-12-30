# Telepítse Void Linuxra

Van egy közösség által létrehozott csomag a **Void Linux** számára a [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes)-ban, amely a következő módon telepíthető:

```bash
Van egy közösség által létrehozott csomag a Void Linux számára a qownnotes srcpkg-ban, amely a következő módon telepíthető:
```

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a hiányzó Secret Service-csomagokat, majd indítsa újra az asztali munkamenetet.

GNOME és a Secret Service-t használó más asztali környezetek esetén:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

KDE Plasma esetén:

```bash
sudo xbps-install -S kwalletmanager
```

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
