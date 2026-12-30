# نصب در فانتو لینوکس

فانتو لینوکس حاوی یک بسته QOwnNotes در [desktop-kit](https://github.com/funtoo/desktop-kit/tree/1.4-release/app-office/qownnotes)است که به صورت خودکار ایجاد شده و قابل نصب در مسیر زیر می باشد:

```bash
sudo emerge -av qownnotes
```

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، بسته‌های لازم Secret Service را نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای GNOME و سایر محیط‌های دسکتاپ مبتنی بر Secret Service:

```bash
sudo emerge -av gnome-extra/gnome-keyring app-crypt/libsecret app-crypt/seahorse
```

برای KDE Plasma:

```bash
sudo emerge -av kde-apps/kwalletmanager kde-frameworks/kwallet
```

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
