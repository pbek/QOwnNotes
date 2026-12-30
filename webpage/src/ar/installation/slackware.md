# التثبيت على Slackware Linux

## Slackware 15.0

ثبّت أولًا [Qt 6 من SlackBuilds.org](https://slackbuilds.org/repository/15.0/libraries/qt6/) مع التبعيات اللازمة.

ثم اجلب مستودع SlackBuilds الخاص بـ QOwnNotes وابنِ التطبيق.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

بعدئذٍ يمكنك تثبيت الحزمة الموَّلدة بالأمر `installpkg`.

[QOwnNotes Slackbuild على GitHub](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت أحد تطبيقات Secret Service ثم أعد تشغيل جلسة سطح المكتب.

في GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service، ثبّت `gnome-keyring` و`libsecret` و`seahorse` من مستودعات Slackware أو من SlackBuilds.

في KDE Plasma، ثبّت دعم KWallet، مثل `kwalletmanager`.

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
