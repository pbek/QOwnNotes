# Installieren unter Debian Linux

## Debian Unstable

Führen Sie die folgenden Shell-Befehle aus, um dem Repository zu vertrauen. Wenn der Schlüssel abläuft, müssen Sie diesen Schritt möglicherweise wiederholen.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
sudo mkdir -p "$(dirname "${SIGNED_BY}")"
curl --fail --silent --show-error --location --proto-redir '=https' https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_Unstable/Release.key | gpg --dearmor | sudo tee "${SIGNED_BY}" > /dev/null
sudo chmod u=rw,go=r "${SIGNED_BY}"
```

Führen Sie die folgenden Shell-Befehle aus, um das Repository hinzuzufügen und QOwnNotes von dort aus zu installieren.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
ARCHITECTURE="$(dpkg --print-architecture)"
echo "deb [arch=${ARCHITECTURE} signed-by=${SIGNED_BY}] https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_Unstable/ /" | sudo tee /etc/apt/sources.list.d/qownnotes.list > /dev/null
sudo apt update
sudo apt install qownnotes
```

::: tip
Dieses Paket wird mit Qt6 erstellt.
:::

[Direkter Download](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_Unstable)

## Debian 13.0

Führen Sie die folgenden Shell-Befehle aus, um dem Repository zu vertrauen. Wenn der Schlüssel abläuft, müssen Sie diesen Schritt möglicherweise wiederholen.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
sudo mkdir -p "$(dirname "${SIGNED_BY}")"
curl --fail --silent --show-error --location --proto-redir '=https' https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_13/Release.key | gpg --dearmor | sudo tee "${SIGNED_BY}" > /dev/null
sudo chmod u=rw,go=r "${SIGNED_BY}"
```

Führen Sie die folgenden Shell-Befehle aus, um das Repository hinzuzufügen und QOwnNotes von dort aus zu installieren.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
ARCHITECTURE="$(dpkg --print-architecture)"
echo "deb [arch=${ARCHITECTURE} signed-by=${SIGNED_BY}] https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_13/ /" | sudo tee /etc/apt/sources.list.d/qownnotes.list > /dev/null
sudo apt update
sudo apt install qownnotes
```

::: tip
Dieses Paket wird mit Qt6 erstellt.
:::

[Direkter Download](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_13)

## Debian 12.0

Führen Sie die folgenden Shell-Befehle aus, um dem Repository zu vertrauen. Wenn der Schlüssel abläuft, müssen Sie diesen Schritt möglicherweise wiederholen.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
sudo mkdir -p "$(dirname "${SIGNED_BY}")"
curl --fail --silent --show-error --location --proto-redir '=https' https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_12/Release.key | gpg --dearmor | sudo tee "${SIGNED_BY}" > /dev/null
sudo chmod u=rw,go=r "${SIGNED_BY}"
```

Führen Sie die folgenden Shell-Befehle aus, um das Repository hinzuzufügen und QOwnNotes von dort aus zu installieren.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
ARCHITECTURE="$(dpkg --print-architecture)"
echo "deb [arch=${ARCHITECTURE} signed-by=${SIGNED_BY}] https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_12/ /" | sudo tee /etc/apt/sources.list.d/qownnotes.list > /dev/null
sudo apt update
sudo apt install qownnotes
```

::: tip
Dieses Paket wird mit Qt6 erstellt.
:::

[Direkter Download](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_12)

## Debian 11.0

Führen Sie die folgenden Shell-Befehle aus, um dem Repository zu vertrauen. Wenn der Schlüssel abläuft, müssen Sie diesen Schritt möglicherweise wiederholen.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
sudo mkdir -p "$(dirname "${SIGNED_BY}")"
curl --fail --silent --show-error --location --proto-redir '=https' https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_11/Release.key | gpg --dearmor | sudo tee "${SIGNED_BY}" > /dev/null
sudo chmod u=rw,go=r "${SIGNED_BY}"
```

Führen Sie die folgenden Shell-Befehle aus, um das Repository hinzuzufügen und QOwnNotes von dort aus zu installieren.

```bash
SIGNED_BY='/etc/apt/keyrings/qownnotes.gpg'
ARCHITECTURE="$(dpkg --print-architecture)"
echo "deb [arch=${ARCHITECTURE} signed-by=${SIGNED_BY}] https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_11/ /" | sudo tee /etc/apt/sources.list.d/qownnotes.list > /dev/null
sudo apt update
sudo apt install qownnotes
```

::: tip
Falls Sie dieses Repository für andere Debian Linux-Versionen verwenden, gehen Sie sicher, dass Sie **Qt** mindestens auf **Version 5.11** installiert haben.
:::

[Direkter Download](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/Debian_11)

::: tip
Falls QOwnNotes `Could not write secret to keychain` protokolliert, installieren Sie die fehlenden Secret-Service-Pakete und starten Sie Ihre Desktop-Sitzung neu.

Für GNOME und andere Desktopumgebungen, die Secret Service verwenden:

```bash
sudo apt install gnome-keyring libsecret-1-0 seahorse
```

Für KDE Plasma:

```bash
sudo apt install kwalletmanager
```

Ist der Schlüsselbund der Desktopumgebung nicht verfügbar, verwendet QOwnNotes das ältere Verschlüsselungsverfahren.
:::
