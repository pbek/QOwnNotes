# التثبيت على CentOS Linux

تتوفر حزم أنشأها _Jörg Woll_ من المجتمع لتوزيعات **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 وOracle 8/9** في الروابط التالية: [حزم QOwnNotes لـ x86_64 على el7](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (قديمة، انتهى دعم CentOS 7), [حزم QOwnNotes لـ ARM على el7](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (قديمة، انتهى دعم CentOS 7), [حزم QOwnNotes لـ x86_64 على el8](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [حزم QOwnNotes لـ x86_64 على el9](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
إذا سجّل QOwnNotes الرسالة `Could not write secret to keychain`، فثبّت حزم Secret Service الناقصة ثم أعد تشغيل جلسة سطح المكتب.

لبيئة GNOME وبيئات سطح المكتب الأخرى التي تعتمد على Secret Service:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

لبيئة KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

يعود QOwnNotes إلى التشفير القديم إذا لم تتوفر سلسلة مفاتيح سطح المكتب.
:::
