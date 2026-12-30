# Installa su Slackware Linux

## Slackware 15.0

Per prima cosa installa [Qt 6 da SlackBuilds.org](https://slackbuilds.org/repository/15.0/libraries/qt6/), con tutte le dipendenze necessarie.

Poi scarica il repository SlackBuilds di QOwnNotes e compila l’applicazione.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

Dopodiché puoi installare il pacchetto generato con `installpkg`.

[QOwnNotes Slackbuild su GitHub](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa un’implementazione di Secret Service e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service, installa `gnome-keyring`, `libsecret` e `seahorse` dai repository di Slackware o da SlackBuilds.

Per KDE Plasma, installa il supporto per KWallet, ad esempio `kwalletmanager`.

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
