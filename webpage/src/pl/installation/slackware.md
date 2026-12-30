# Zainstaluj na Slackware Linux

## Slackware 15.0

Najpierw zainstaluj [Qt 6 z serwisu SlackBuilds.org](https://slackbuilds.org/repository/15.0/libraries/qt6/) wraz z wymaganymi zależnościami.

Następnie pobierz repozytorium SlackBuilds dla QOwnNotes i zbuduj aplikację.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

Następnie możesz zainstalować wygenerowany pakiet za pomocą `installpkg`.

[QOwnNotes Slackbuild on GitHub](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj implementację Secret Service i uruchom ponownie sesję graficzną.

W GNOME i innych środowiskach graficznych korzystających z Secret Service zainstaluj pakiety `gnome-keyring`, `libsecret` i `seahorse` z repozytoriów Slackware lub z serwisu SlackBuilds.

W KDE Plasma zainstaluj obsługę KWallet, na przykład pakiet `kwalletmanager`.

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
