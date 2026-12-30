# Installa su CentOS Linux

Sono disponibili pacchetti della comunità per **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 e Oracle 8/9**, preparati da _Jörg Woll_: [Pacchetti QOwnNotes per x86_64 su el7](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (obsoleti, CentOS 7 non è più supportato), [Pacchetti QOwnNotes per ARM su el7](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (obsoleti, CentOS 7 non è più supportato), [Pacchetti QOwnNotes per x86_64 su el8](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [Pacchetti QOwnNotes per x86_64 su el9](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

Per KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
