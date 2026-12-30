# Installieren unter CentOS Linux

Von _Jörg Woll_ bereitgestellte Community-Pakete für **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 und Oracle 8/9** finden Sie hier: [QOwnNotes-Pakete für x86_64 auf el7](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (veraltet, Unterstützung für CentOS 7 beendet), [QOwnNotes-Pakete für ARM auf el7](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (veraltet, Unterstützung für CentOS 7 beendet), [QOwnNotes-Pakete für x86_64 auf el8](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [QOwnNotes-Pakete für x86_64 auf el9](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete und starten Sie Ihre Desktop-Sitzung neu.

Für GNOME und andere Desktopumgebungen, die Secret Service verwenden:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

Für KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
