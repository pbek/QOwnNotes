# Solus에 설치

[Solus Project](https://getsol.us/)에서 유지 관리하는 `qownnotes` 패키지가 있습니다.

다음을 입력하여 설치할 수 있습니다:

```bash
sudo eopkg install qownnotes
```

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

KDE Plasma에서는 설정된 저장소에서 KWallet 지원 패키지를 설치하세요.

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
