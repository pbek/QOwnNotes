# Installatie op CentOS Linux

Er zijn gemeenschapspakketten voor **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 en Oracle 8/9**, gemaakt door _Jörg Woll_: [QOwnNotes-pakketten voor x86_64 op el7](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (verouderd, CentOS 7 wordt niet meer ondersteund), [QOwnNotes-pakketten voor ARM op el7](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (verouderd, CentOS 7 wordt niet meer ondersteund), [QOwnNotes-pakketten voor x86_64 op el8](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [QOwnNotes-pakketten voor x86_64 op el9](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
Als QOwnNotes `Could not write secret to keychain` vastlegt in het logboek, installeer dan de ontbrekende Secret Service-pakketten en start uw bureaubladsessie opnieuw.

Voor GNOME en andere bureaubladomgevingen die Secret Service gebruiken:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

Voor KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

QOwnNotes valt terug op de oudere versleutelingsmethode als de sleutelbos van de bureaubladomgeving niet beschikbaar is.
:::
