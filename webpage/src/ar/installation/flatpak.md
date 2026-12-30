# التثبيت كحزمة Flatpak

يتعهد المجتمع حزمة Flatpak تسمى `org.qownnotes.QOwnNotes` على [Flathub](https://flathub.org/apps/details/org.qownnotes.QOwnNotes).

يمكنك تثبيتها بكتابة:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

بعدئذٍ سيمكنك تشغيل QOwnNotes بالأمر `flatpak run org.qownnotes.QOwnNotes`.

::: tip
معلومة نرجو الإبلاغ عن علل حزمة Flatpak في صفحة [مسائل QOwnNotes Flatpak](https://github.com/flathub/org.qownnotes.QOwnNotes/issues).
:::

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت حزم Secret Service الناقصة على النظام المضيف ثم أعد تشغيل جلسة سطح المكتب.

في GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service، ثبّت `gnome-keyring` و`libsecret` و`seahorse`.

في KDE Plasma، ثبّت دعم KWallet، مثل `kwalletmanager`.

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
