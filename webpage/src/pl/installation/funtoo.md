# Install on Funtoo Linux

Funtoo Linux ma automatycznie wygenerowany pakiet QOwnNotes w [zestawie na komputery](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes) i można go zainstalować w następujący sposób:

```bash
sudo emerge -av qownnotes
```

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj brakujące pakiety Secret Service i uruchom ponownie sesję graficzną.

Dla GNOME i innych środowisk graficznych korzystających z Secret Service:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

Dla KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
