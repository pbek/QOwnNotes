# Telepítés a Gentoo Linux rendszerre

Adja hozzá a QOwnNotes adattárat a következő paranccsal (lásd: [eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository)).

```bash
sudo eselect repository enable qownnotes-overlay
```

Ezután telepítheti a QOwnNotes programot a szokásos módon.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[QOwnNotes overlay a GitHubon](https://github.com/qownnotes/gentoo-overlay/)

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
