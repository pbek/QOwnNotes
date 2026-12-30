# التثبيت على Gentoo Linux

أضف مستودع QOwnNotes بالأمر التالي (انظر [eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository)).

```bash
sudo eselect repository enable qownnotes-overlay
```

عندئذٍ يمكنك تثبيت QOwnNotes بالطريقة المعتادة.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[QOwnNotes overlay على GitHub](https://github.com/qownnotes/gentoo-overlay/)

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت حزم Secret Service الناقصة ثم أعد تشغيل جلسة سطح المكتب.

لبيئة GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

لبيئة KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
