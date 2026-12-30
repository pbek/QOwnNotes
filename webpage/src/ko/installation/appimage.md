# AppImage로 설치

[QOwnNotes 릴리스 페이지](https://github.com/pbek/QOwnNotes/releases)에서 최신 AppImage를 다운로드할 수 있습니다. 해당 페이지의 이름은 `QOwnNotes-x86_64.AppImage`와 같아야 합니다.

::: tip
[jq](https://stedolan.github.io/jq/)가 설치되어 있다면 최신 AppImage를 직접 다운로드할 수도 있습니다:

```bash
# query the latest Linux release from the QOwnNotes API, parse the JSON for the URL and download it
curl -L https://api.qownnotes.org/latest_releases/linux | jq .url | xargs curl -Lo QOwnNotes-x86_64.AppImage
```

:::

그런 다음 파일에 대한 실행 권한을 변경할 수 있습니다:

```bash
chmod a+x QOwnNotes-*.AppImage
```

그런 다음 AppImage를 실행하여 QOwnNotes를 실행할 수 있습니다.

Current QOwnNotes AppImages include the required FUSE userspace library and do not require `libfuse2` to be installed separately. The system still needs kernel FUSE support. Older QOwnNotes AppImages may still require `libfuse2`.

::: warning
**자동 업데이트** 프로그램을 사용하려면 앱 이미지를 홈 디렉터리와 같이 사용자 계정이 쓰기 액세스할 수 있는 위치에 놓으십시오.
:::

::: tip
glibc 버전이 너무 오래되어 앱이미지를 실행하는 데 문제가 있는 경우 [OBS에서 빌드한 AppImage](https://download.opensuse.org/repositories/home:/pbek:/QOwnNotes/AppImage/QOwnNotes-latest-x86_64.AppImage)를 사용해 볼 수 있으며, 이 앱이미지는 glibc 2.16으로 빌드해야 합니다.
:::

## Fcitx input on KDE Plasma Wayland

If Chinese or other input through Fcitx 5 does not work in the AppImage on **KDE Plasma with native Wayland**, a global `QT_IM_MODULE=fcitx` setting may be the cause. The AppImage bundles its own Qt but currently does not include the Fcitx Qt input-method plugin. Explicitly requesting that plugin prevents Qt from using native Wayland input.

Fully quit QOwnNotes first, including any instance in the system tray, then try:

```bash
env -u QT_IM_MODULE ./QOwnNotes-x86_64.AppImage
```

If you also have `QT_IM_MODULES` configured, unset both variables for this launch:

```bash
env -u QT_IM_MODULE -u QT_IM_MODULES ./QOwnNotes-x86_64.AppImage
```

Select **Fcitx 5** in Plasma's **System Settings → Virtual Keyboard** so that Plasma starts it with the required Wayland connection. See [Fcitx's Plasma/Wayland guidance](https://fcitx-im.org/wiki/Using_Fcitx_5_on_Wayland#KDE_Plasma).

These commands only change the environment for this launch. If this resolves the problem, use the same environment override in an application-specific launcher rather than changing your global input-method settings.

::: warning
This workaround is for native Wayland input on KDE Plasma, not X11/XWayland.
Do not unset input-method variables globally: other applications may need them.
If you need direct Fcitx Qt integration, consider the native QOwnNotes package
from your distribution instead.
:::

For the investigation and confirmed workaround, see [issue #3849](https://github.com/pbek/QOwnNotes/issues/3849).

## 포터블 모드

`--portable` 인수를 전달하여 AppImage를 **포터블 모드**에서 실행할 수 있습니다:

```bash
./QOwnNotes-x86_64.AppImage --portable
```

포터블 모드에서는 모든 응용 프로그램 데이터가 홈 디렉터리가 아닌 AppImage 파일 옆의 `Data` 폴더에 저장됩니다. 여기에는 다음이 포함됩니다:

- 설정 (`Data/QOwnNotes.ini`)
- 노트 데이터베이스 (`Data/QOwnNotes.sqlite`)
- 당신의 노트 (`Data/Notes/`)
- 스크립트, 철자 검사 사전 및 기타 응용 프로그램 데이터

이렇게 하면 USB 드라이브나 기타 휴대용 저장 장치에 모든 노트와 함께 QOwnNotes를 쉽게 휴대할 수 있습니다.

::: tip
AppImage 파일이 포함된 디렉터리가 쓰기 가능한지 확인하여, 그 옆에 `Data` 폴더를 만들 수 있도록 합니다.
:::

::: tip
If QOwnNotes logs `Could not write secret to keychain`, install the missing Secret Service packages on your Linux distribution and restart your desktop session.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경에서는 `gnome-keyring`, `libsecret`, `seahorse`를 설치하세요.

KDE Plasma에서는 `kwalletmanager`와 같은 KWallet 지원 패키지를 설치하세요.

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
