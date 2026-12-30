# Installieren unter Slackware Linux

## Slackware 15.0

Installieren Sie zuerst [Qt 6 von SlackBuilds.org](https://slackbuilds.org/repository/15.0/libraries/qt6/) einschließlich der benötigten Abhängigkeiten.

Checken Sie anschließend das SlackBuilds-Repository für QOwnNotes aus und erstellen Sie die Anwendung.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

Danach können Sie das generierte Paket mit `installpkg` installieren.

[QOwnNotes Slackbuild auf GitHub](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie eine Secret-Service-Implementierung und starten Sie Ihre Desktop-Sitzung neu.

Installieren Sie für GNOME und andere Desktopumgebungen mit Secret Service die Pakete `gnome-keyring`, `libsecret` und `seahorse` aus Ihren Slackware-Paketquellen oder aus SlackBuilds.

Installieren Sie für KDE Plasma KWallet-Unterstützung, beispielsweise `kwalletmanager`.

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
