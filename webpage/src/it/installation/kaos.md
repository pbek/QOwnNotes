# Installa su KaOS Linux

C'è un pacchetto `qownnotes` gestito dalla comunità nel repository [KaOS Community Packages](https://github.com/KaOS-Community-Packages/qownnotes).

Puoi installarlo digitando:

```bash
kcp -i qownnotes
```

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti e riavvia la sessione desktop.

Per KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

Per GNOME e gli altri ambienti desktop basati su Secret Service, installa `gnome-keyring`, `libsecret` e `seahorse` dai repository configurati.

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
