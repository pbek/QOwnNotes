# Zainstaluj na Gentoo Linux

Dodaj repozytorium QOwnNotes za pomocą następującego polecenia (zobacz [eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository)).

```bash
sudo eselect repository enable qownnotes-overlay
```

Następnie możesz zainstalować QOwnNotes w zwykły sposób.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[Nakładka QOwnNotes na GitHub](https://github.com/qownnotes/gentoo-overlay/)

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
