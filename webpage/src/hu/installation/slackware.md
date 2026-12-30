# Telepítse a Slackware Linux rendszerre

## Slackware 15.0

Először telepítse a [Qt 6-ot a SlackBuilds.org oldaláról](https://slackbuilds.org/repository/15.0/libraries/qt6/) a szükséges függőségekkel együtt.

Ezután töltse le a QOwnNotes SlackBuilds-tárolóját, és állítsa össze az alkalmazást.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

Ezt követően telepítheti a létrehozott csomagot a `installpkg` paranccsal.

[QOwnNotes Slackbuild a GitHubon](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
Ha a QOwnNotes naplójában a `Could not write secret to keychain` üzenet jelenik meg, telepítse a Secret Service valamelyik megvalósítását, majd indítsa újra az asztali munkamenetet.

GNOME és más Secret Service-t használó asztali környezetek esetén telepítse a `gnome-keyring`, `libsecret` és `seahorse` csomagokat a Slackware tárolóiból vagy a SlackBuilds oldaláról.

KDE Plasma esetén telepítse a KWallet támogatását, például a `kwalletmanager` csomagot.

Ha az asztali környezet kulcstartója nem érhető el, a QOwnNotes a korábbi titkosítási módot használja.
:::
