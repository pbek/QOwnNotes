# التثبيت على KaOS Linux

يتعهد المجتمع حزمة `qownnotes` في مستودع [حزم مجتمع KaOS](https://github.com/KaOS-Community-Packages/qownnotes).

يمكنك تثبيتها بكتابة:

```bash
kcp -i qownnotes
```

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت حزم Secret Service الناقصة ثم أعد تشغيل جلسة سطح المكتب.

لبيئة KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

في GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service، ثبّت `gnome-keyring` و`libsecret` و`seahorse` من المستودعات المضبوطة لديك.

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
