# Flatpak으로 설치

[Flathub](https://flathub.org/apps/details/org.qownnotes.QOwnNotes)에 유지 관리되는 커뮤니티인 Flatpak `org.qownnotes.QOwnNotes`가 있습니다.

다음을 입력하여 설치할 수 있습니다:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

그런 다음 `flatpak run org.qownnotes.QOwnNotes` 명령으로 QOwnNotes를 실행할 수 있어야 합니다.

::: tip
정보 [QOwnNotes Flatpak Issues](https://github.com/flathub/org.qownnotes.QOwnNotes/issues)에서 Flatpak 패키지 관련 이슈를 열어주세요.
:::

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 호스트 시스템에 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경에서는 `gnome-keyring`, `libsecret`, `seahorse`를 설치하세요.

KDE Plasma에서는 `kwalletmanager`와 같은 KWallet 지원 패키지를 설치하세요.

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
