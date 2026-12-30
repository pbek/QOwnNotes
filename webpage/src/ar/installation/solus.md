# التثبيت على Solus

يتعهد [مشروع Solus](https://getsol.us/) حزمة `qownnotes`.

يمكنك تثبيتها بكتابة:

```bash
sudo eopkg install qownnotes
```

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت حزم Secret Service الناقصة ثم أعد تشغيل جلسة سطح المكتب.

لبيئة GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

في KDE Plasma، ثبّت دعم KWallet من المستودعات المضبوطة لديك.

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
