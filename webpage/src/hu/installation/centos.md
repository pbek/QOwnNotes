# Telepítés a CentOS Linux rendszerre

A **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 és Oracle 8/9** rendszerekhez _Jörg Woll_ készített közösségi csomagokat: [QOwnNotes-csomagok x86_64 architektúrához az el7 rendszeren](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (elavult; a CentOS 7 támogatása lejárt), [QOwnNotes-csomagok ARM architektúrához az el7 rendszeren](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (elavult; a CentOS 7 támogatása lejárt), [QOwnNotes-csomagok x86_64 architektúrához az el8 rendszeren](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [QOwnNotes-csomagok x86_64 architektúrához az el9 rendszeren](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a hiányzó Secret Service-csomagokat, majd indítsa újra az asztali munkamenetet.

GNOME és a Secret Service-t használó más asztali környezetek esetén:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

KDE Plasma esetén:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
