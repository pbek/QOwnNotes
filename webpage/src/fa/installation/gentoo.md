# نصب در جنتو لینوکس

مخزن QOwnNotes را با فرمان زیر اضافه کنید ( [eselect-repository](https://wiki.gentoo.org/wiki/Eselect/Repository) را ملاحظه کنید).

```bash
sudo eselect repository enable qownnotes-overlay
```

سپس طبق معمول می توانید QOwnNotes را نصب کنید.

```bash
sudo emerge --sync qownnotes-overlay && sudo emerge -av qownnotes
```

[QOwnNotes با گیت هاب همپوشانی می کند](https://github.com/qownnotes/gentoo-overlay/)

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
