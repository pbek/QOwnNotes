# Installieren unter Void Linux

Mit [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes) gibt es ein von der Community erstelltes Paket für **Void Linux**, das wie folgt installiert werden kann:

```bash
# Synchronisieren Sie entfernte Repository-Indexdateien und installieren Sie QOwnNotes
xbps-install -S qownnotes
```

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete und starten Sie Ihre Desktop-Sitzung neu.

Für GNOME und andere Desktopumgebungen, die Secret Service verwenden:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

Für KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
