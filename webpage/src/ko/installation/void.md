# Void Linux에 설치

다음과 같은 방법으로 설치할 수 있는 [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes)의 **Void Linux**용 커뮤니티 생성 패키지가 있습니다:

```bash
# Synchronize remote repository index files and install QOwnNotes
xbps-install -S qownnotes
```

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
