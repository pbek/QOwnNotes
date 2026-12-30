# Zainstaluj na KaOS Linux

Istnieje pakiet zarządzany przez społeczność `qownnotes` w repozytorium [KaOS Community Packages](https://github.com/KaOS-Community-Packages/qownnotes).

Możesz go zainstalować, wpisując:

```bash
kcp -i qownnotes
```

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj brakujące pakiety Secret Service i uruchom ponownie sesję graficzną.

Dla KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

W GNOME i innych środowiskach graficznych korzystających z Secret Service zainstaluj pakiety `gnome-keyring`, `libsecret` i `seahorse` ze skonfigurowanych repozytoriów.

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
