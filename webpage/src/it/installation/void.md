# Installa su Void Linux

C'è un pacchetto gestito dalla comunità per **Void Linux** in [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes) che può essere installato nel seguente modo:

```bash
# Sincronizza i file di un archivio remoto e installa QOwnNotes
xbps-install -S qownnotes
```

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

Per KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
