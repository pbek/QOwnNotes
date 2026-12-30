# Zainstaluj jako Flatpak

Istnieje społeczność Flatpak `org.qownnotes.QOwnNotes` na [Flathub](https://flathub.org/apps/details/org.qownnotes.QOwnNotes).

Możesz go zainstalować, wpisując:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

Następnie możesz uruchomić QOwnNotes poleceniem `flatpak run org.qownnotes.QOwnNotes`.

::: tip
Informacja Problemy z pakietem Flatpak zgłaszaj w sekcji [Zgłoszenia dotyczące pakietu Flatpak QOwnNotes](https://github.com/flathub/org.qownnotes.QOwnNotes/issues).
:::

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj brakujące pakiety Secret Service w systemie gospodarza i uruchom ponownie sesję graficzną.

W GNOME i innych środowiskach graficznych korzystających z Secret Service zainstaluj pakiety `gnome-keyring`, `libsecret` i `seahorse`.

W KDE Plasma zainstaluj obsługę KWallet, na przykład pakiet `kwalletmanager`.

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
