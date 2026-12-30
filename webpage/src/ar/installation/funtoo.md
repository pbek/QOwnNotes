# التثبيت على Funtoo Linux

Funtoo Linux لديها حزمة QOwnNotes موّلدة آليا في [desktop-kit](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes) ويمكن تثبيتها بالطريقة التالية:

```bash
sudo emerge -av qownnotes
```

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
