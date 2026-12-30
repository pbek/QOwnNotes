# نصب در لینوکس KaOS

یک بسته نگهداری شده جمعی برای `qownnotes` در مخزن [بسته های انجمن KaOS](https://github.com/KaOS-Community-Packages/qownnotes) موجود است.

می توانید آن را با تایپ عبارت زیر نصب کنید:

```bash
kcp -i qownnotes
```

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، بسته‌های لازم Secret Service را نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای KDE Plasma:

```bash
sudo pacman -S kwalletmanager kwallet
```

برای GNOME و سایر محیط‌های دسکتاپ مبتنی بر Secret Service، بسته‌های `gnome-keyring`، `libsecret` و `seahorse` را از مخزن‌های پیکربندی‌شده نصب کنید.

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
