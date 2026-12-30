# Slackware Linux에 설치

## Slackware 15.0

먼저 [SlackBuilds.org의 Qt 6](https://slackbuilds.org/repository/15.0/libraries/qt6/)을 필요한 종속성과 함께 설치하세요.

그런 다음 QOwnNotes SlackBuilds 저장소를 체크아웃하고 애플리케이션을 빌드하세요.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

그런 다음 생성된 패키지를 `installpkg`로 설치할 수 있습니다.

[GitHub의QOwnNotes Slackbuild](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 Secret Service 구현체를 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경에서는 Slackware 저장소 또는 SlackBuilds에서 `gnome-keyring`, `libsecret`, `seahorse`를 설치하세요.

KDE Plasma에서는 `kwalletmanager`와 같은 KWallet 지원 패키지를 설치하세요.

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
