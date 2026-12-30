# Zainstaluj na CentOS Linux

_Jörg Woll_ przygotował pakiety społecznościowe dla systemów **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 oraz Oracle 8/9**: [Pakiety QOwnNotes dla x86_64 w el7](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (przestarzałe, zakończono wsparcie dla CentOS 7), [Pakiety QOwnNotes dla ARM w el7](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (przestarzałe, zakończono wsparcie dla CentOS 7), [Pakiety QOwnNotes dla x86_64 w el8](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [Pakiety QOwnNotes dla x86_64 w el9](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
Jeśli QOwnNotes zapisze w dzienniku komunikat `Could not write secret to keychain`, zainstaluj brakujące pakiety Secret Service i uruchom ponownie sesję graficzną.

Dla GNOME i innych środowisk graficznych korzystających z Secret Service:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

Dla KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

Jeśli pęk kluczy środowiska graficznego jest niedostępny, QOwnNotes użyje starszej metody szyfrowania.
:::
