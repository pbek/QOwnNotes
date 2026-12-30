# Installa su Ubuntu Linux, Elementary OS e Linux Mint

## Ubuntu Linux 24.04 or newer, elementary OS, Linux Mint 22.1 or newer

Install **QOwnNotes** on **Ubuntu Linux** (minimum 24.04) using the PPA repository. This version of QOwnNotes is built with Qt6.

Nota che ci sono anche pacchetti per ARM nel repository, nel caso tu voglia usare QOwnNotes su un **Raspberry Pi**.

Apri un terminale e inserisci le seguenti righe per aggiungere il repository e installare QOwnNotes.

```bash
# Remove Qt5 PPA in case you had it installed
sudo add-apt-repository --remove ppa:pbek/qownnotes

# Add Qt6 PPA
sudo add-apt-repository ppa:pbek/qownnotes-qt6

# Install QOwnNotes
sudo apt-get update
sudo apt-get install qownnotes
```

[Download diretto](https://launchpad.net/~pbek/+archive/ubuntu/qownnotes-qt6/+packages)

If you find any issues, please report them on [QOwnNotes Issues on GitHub](https://github.com/pbek/QOwnNotes/issues)!

## QOwnNotes Qt5 legacy

The Qt5 PPA is no longer updated. Existing packages remain available for older Ubuntu Linux, elementary OS and Linux Mint installations that cannot use the Qt6 PPA.

Install the final Qt5 package on **Ubuntu Linux** (minimum 20.04) using the PPA repository.

Nota che ci sono anche pacchetti per ARM nel repository, nel caso tu voglia usare QOwnNotes su un **Raspberry Pi**.

Apri un terminale e inserisci le seguenti righe per aggiungere il repository e installare QOwnNotes.

```bash
sudo add-apt-repository ppa:pbek/qownnotes
sudo apt-get update
sudo apt-get install qownnotes
```

[Download diretto](https://launchpad.net/~pbek/+archive/ubuntu/qownnotes/+packages)

## Vecchie distribuzioni e derivati di Ubuntu Linux

Best try to use the AppImage from [QOwnNotes Releases on GitHub](https://github.com/pbek/QOwnNotes/releases).

See [Install as AppImage](./appimage.md) for more information.

## Repository OBS

The [Open Build Service](https://build.opensuse.org/package/show/home:pbek:QOwnNotes/desktop-cmake3) also provides QOwnNotes packages built with CMake and Qt6 for Ubuntu 24.04 and newer. The older Qt5 OBS package is no longer updated.

Below are example calls for the xUbuntu 24.04 repository.

Run the following shell command to trust the repository.

```bash
wget http://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/xUbuntu_24.04/Release.key -O - | sudo apt-key add -
```

Run the following shell commands to add the repository and install QOwnNotes from there.

```bash
sudo su -
sh -c "echo 'deb http://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/xUbuntu_24.04/ /' >> /etc/apt/sources.list.d/qownnotes.list"
apt-get update
apt-get install qownnotes
```

[Download diretto](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/xUbuntu_24.04)

::: tip
Se QOwnNotes registra `Could not write secret to keychain`, installa i pacchetti Secret Service mancanti e riavvia la sessione desktop.

Per GNOME e gli altri ambienti desktop basati su Secret Service:

```bash
sudo apt install gnome-keyring libsecret-1-0 seahorse
```

Per KDE Plasma:

```bash
sudo apt install kwalletmanager
```

Se il portachiavi del desktop non è disponibile, QOwnNotes usa il metodo di cifratura precedente.
:::
