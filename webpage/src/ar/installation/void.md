# التثبيت على Void Linux

توجد حزمة أنشأها المجتمع لتوزيعة **Void Linux** في [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes)، والتي يمكن تثبيتها كالتالي:

```bash
# زامن ملفات دليل المستودع البعيد وثبّت التطبيق
xbps-install -S qownnotes
```

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت حزم Secret Service الناقصة ثم أعد تشغيل جلسة سطح المكتب.

لبيئة GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

لبيئة KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
