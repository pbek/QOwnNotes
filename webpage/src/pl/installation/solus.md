# Zainstaluj na Solus

Istnieje pakiet `qownnotes` obsługiwany przez [Projekt Solus](https://getsol.us/).

Możesz go zainstalować, wpisując:

```bash
sudo eopkg install qownnotes
```

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj brakujące pakiety Secret Service i uruchom ponownie sesję graficzną.

Dla GNOME i innych środowisk graficznych korzystających z Secret Service:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

W KDE Plasma zainstaluj obsługę KWallet ze skonfigurowanych repozytoriów.

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
