# نصب در سنت او اس لینوکس

بسته‌های جامعه برای **RHEL 8/9, AlmaLinux 8/9, RockyLinux 8/9, CentOS 8/9 و Oracle 8/9** را _Jörg Woll_ تهیه کرده است: [بسته‌های QOwnNotes برای x86_64 در el7](http://wilhelm949.spdns.org:10443/w3bservice/7/x86_64/w3bservice/Packages/repoview/qownnotes.html) (منسوخ؛ پشتیبانی CentOS 7 پایان یافته است), [بسته‌های QOwnNotes برای ARM در el7](http://wilhelm949.spdns.org:10443/w3bservice/7/armhfp/w3bservice/Packages/repoview/qownnotes.html) (منسوخ؛ پشتیبانی CentOS 7 پایان یافته است), [بسته‌های QOwnNotes برای x86_64 در el8](http://wilhelm949.spdns.org:10443/w3bservice/8/x86_64/w3bservice/Packages/repoview/qownnotes.html). [بسته‌های QOwnNotes برای x86_64 در el9](http://wilhelm949.spdns.org:10443/w3bservice/9/x86_64/w3bservice/Packages/repoview/qownnotes.html).

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، بسته‌های لازم Secret Service را نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای GNOME و سایر محیط‌های دسکتاپ مبتنی بر Secret Service:

```bash
sudo dnf install gnome-keyring libsecret seahorse
```

برای KDE Plasma:

```bash
sudo dnf install kwalletmanager kf6-kwallet
```

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
