# Install on Void Linux

Istnieje pakiet stworzony przez społeczność dla **Void Linux** w [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes), który można zainstalować w następujący sposób:

```bash
# Synchronizuj pliki indeksu zdalnego repozytorium i zainstaluj QOwnNotes xbps-install -S qownnotes
```

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj brakujące pakiety Secret Service i uruchom ponownie sesję graficzną.

Dla GNOME i innych środowisk graficznych korzystających z Secret Service:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

Dla KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
