# Als Flatpak installieren

Es gibt ein von der Community gepflegtes Flatpak `org.qownnotes.QOwnNotes` auf [Flathub](https://flathub.org/apps/details/org.qownnotes.QOwnNotes).

Sie können es installieren, indem Sie Folgendes eingeben:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

Danach sollten Sie QOwnNotes mit dem Befehl `flatpak run org.qownnotes.QOwnNotes` ausführen.

::: tip Info
Bitte eröffnen Sie GitHub-issues mit dem Flatpak-Paket unter [QOwnNotes Flatpak Issues](https://github.com/flathub/org.qownnotes.QOwnNotes/issues).
:::

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete auf dem Hostsystem und starten Sie Ihre Desktop-Sitzung neu.

Installieren Sie für GNOME und andere Desktopumgebungen mit Secret Service die Pakete `gnome-keyring`, `libsecret` und `seahorse`.

Installieren Sie für KDE Plasma KWallet-Unterstützung, beispielsweise `kwalletmanager`.

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
