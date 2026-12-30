# Installieren unter KaOS Linux

Im Repository [KaOS Community Packages](https://github.com/KaOS-Community-Packages/qownnotes) befindet sich ein von der Community gepflegtes Paket `qownnotes`.

Sie können es installieren, indem Sie Folgendes eingeben:

```bash
kcp -i qownnotes
```

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete und starten Sie Ihre Desktop-Sitzung neu.

Für KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

Installieren Sie für GNOME und andere Desktopumgebungen mit Secret Service die Pakete `gnome-keyring`, `libsecret` und `seahorse` aus den eingerichteten Paketquellen.

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
