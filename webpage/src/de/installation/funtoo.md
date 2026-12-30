# Installieren unter Funtoo Linux

Funtoo Linux hat ein automatisch generiertes QOwnNotes-Paket im [desktop-kit](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes) und kann auf folgende Weise installiert werden:

```bash
sudo emerge -av qownnotes
```

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete und starten Sie Ihre Desktop-Sitzung neu.

Für GNOME und andere Desktopumgebungen, die Secret Service verwenden:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

Für KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
