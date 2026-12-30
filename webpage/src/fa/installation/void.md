# نصب در ووید لینوکس

یک بسته ساخت جمعی برای **ووید لینوکس** در [qownnotes srcpkg](https://github.com/void-linux/void-packages/tree/master/srcpkgs/qownnotes) در دسترس قرار دارد که به روش زیر قابل نصب می باشد:

```bash
# Synchronize remote repository index files and install QOwnNotes
xbps-install -S qownnotes
```

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، بسته‌های لازم Secret Service را نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای GNOME و سایر محیط‌های دسکتاپ مبتنی بر Secret Service:

```bash
sudo xbps-install -S gnome-keyring libsecret seahorse
```

برای KDE Plasma:

```bash
sudo xbps-install -S kwalletmanager
```

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
