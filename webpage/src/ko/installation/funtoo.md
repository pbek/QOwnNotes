# Funtoo Linux에 설치

Funtoo Linux에는 [데스크톱 키트](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes)로 자동 생성된 QOwnNotes 패키지가 있으며 다음과 같은 방법으로 설치할 수 있습니다:

```bash
sudo emerge -av qownnotes
```

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
