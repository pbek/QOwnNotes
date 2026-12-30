# Installa come Flatpak

C'è un Flatpak `org.qownnotes.QOwnNotes` manutenuto dalla comunità su [Flathub](https://flathub.org/apps/details/org.qownnotes.QOwnNotes).

Puoi installarlo digitando:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

Successivamente dovresti essere in grado di eseguire QOwnNotes con il comando `flatpak run org.qownnotes.QOwnNotes`.

::: tip Info
Si prega di riferire le problematiche con il pacchetto di Flatpak su [QOwnNotes Flatpak Issues](https://github.com/flathub/org.qownnotes.QOwnNotes/issues).
:::

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti nel sistema host e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service, installa `gnome-keyring`, `libsecret` e `seahorse`.

Per KDE Plasma, installa il supporto per KWallet, ad esempio `kwalletmanager`.

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
