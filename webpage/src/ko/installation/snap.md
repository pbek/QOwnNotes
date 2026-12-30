# 스냅으로 설치

There is a snap `qownnotes` in the [Snap store](https://snapcraft.io/qownnotes). The current AMD64 snap uses Qt 6.

다음을 입력하여 설치할 수 있습니다:

```bash
snap install qownnotes
```

그런 다음 `qownnotes` 명령을 사용하여 QOnNotes를 실행할 수 있습니다.

::: tip
[스냅](http://snapcraft.io)은 Ubuntu, Arch Linux, Debian, Fedora, openSUSE, Gentoo Linux, OpenWRT, 오픈 임베디드 및 yocto 프로젝트와 같은 많은 리눅스 배포판에서 작업하고 있습니다.
:::

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 호스트 시스템에 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경에서는 `gnome-keyring`, `libsecret`, `seahorse`를 설치하세요.

KDE Plasma에서는 `kwalletmanager`와 같은 KWallet 지원 패키지를 설치하세요.

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::

::: tip
In a Wayland session the snap runs natively on Wayland, otherwise it uses X11. If you run into Wayland related issues, you can force X11 (XWayland) by starting QOwnNotes with `QOWNNOTES_SNAP_FORCE_X11=1 qownnotes`.
:::

::: tip
The Qt6 snap uses the host desktop's file chooser through `xdg-desktop-portal`. Install `xdg-desktop-portal` and your desktop's portal backend (for example, `xdg-desktop-portal-cosmic`, `xdg-desktop-portal-gnome`, or `xdg-desktop-portal-kde`) on the host to use its native file chooser. Without a working portal, Qt falls back to an in-snap file chooser.

The home directory shown in file dialogs is your real home directory. Settings, databases, and caches remain in the snap's private storage; existing note folders are not moved. Snap confinement still limits which folders can be accessed.
:::

## Legacy Qt 5 snap

The legacy Qt 5-named GitHub Snap jobs are retired starting with QOwnNotes 26.10.15. Use the Qt 6 Store snap for ongoing updates. If your system cannot run the current snap, the final genuine Qt 5 AMD64 build, `QOwnNotes-Qt5-amd64.snap`, and its SHA-256 checksum remain available in the [26.10.6 release](https://github.com/pbek/QOwnNotes/releases/tag/v26.10.6). It will not receive further updates. Later releases' artifacts with the same Qt 5 filename already contain Qt 6 and are not a Qt 5 fallback.
