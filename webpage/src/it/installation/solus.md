# Installa su Solus

Esiste un pacchetto `qownnotes` mantenuto dal [Progetto Solus](https://getsol.us/).

Puoi installarlo digitando:

```bash
sudo eopkg install qownnotes
```

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

Per KDE Plasma, installa il supporto per KWallet dai repository configurati.

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
