# Gentoo Linux에 설치

다음 명령을 사용하여 QOwnNotes 저장소를 추가합니다 ([eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository) 참조).

```bash
sudo eselect repository enable qownnotes-overlay
```

그런 다음 일반적인 방법으로 QOwnNotes를 설치할 수 있습니다.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[GitHub의 QOwnNotes 오버레이](https://github.com/qownnotes/gentoo-overlay/)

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
