# Installieren unter Solus

Es gibt ein `qownnotes`-Paket, das vom [Solus Project](https://getsol.us/) verwaltet wird.

Sie können es installieren, indem Sie Folgendes eingeben:

```bash
sudo eopkg install qownnotes
```

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete und starten Sie Ihre Desktop-Sitzung neu.

Für GNOME und andere Desktopumgebungen, die Secret Service verwenden:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

Installieren Sie für KDE Plasma KWallet-Unterstützung aus den eingerichteten Paketquellen.

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
