# KaOS Linux에 설치

[KaOS Community Packages](https://github.com/KaOS-Community-Packages/qownnotes) 저장소에는 커뮤니티 유지보수 패키지 `qownnotes`가 있습니다.

다음을 입력하여 설치할 수 있습니다:

```bash
kcp -i qownnotes
```

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 설치하고 데스크톱 세션을 다시 시작하세요.

KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경에서는 설정된 저장소에서 `gnome-keyring`, `libsecret`, `seahorse`를 설치하세요.

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
