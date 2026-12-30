# CentOS Linux에 설치

커뮤니티에서 만든 **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 및 Oracle 8/9용 패키지**는 _Jörg Woll_의 다음 링크에서 확인할 수 있습니다. [el7용 x86_64용 QOwnNotes 패키지](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html)는 CentOS 7 EOL에서 지원 중단되었습니다, [el7용 ARM용 QOwnNotes 패키지](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html)는 CentOS 7 EOL을 지원 되었습니다, [el8용 x86_64용 QOwnNotes 패키지](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html)입니다. [el9용 x86_64용 QOwnNotes 패키지입니다](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
QOwnNotes 로그에 `Could not write secret to keychain`가 나타나면 누락된 Secret Service 패키지를 설치하고 데스크톱 세션을 다시 시작하세요.

GNOME 및 Secret Service를 사용하는 다른 데스크톱 환경:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

데스크톱 키체인을 사용할 수 없으면 QOwnNotes는 기존 암호화 방식으로 돌아갑니다.
:::
