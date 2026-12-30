# نصب در سولوس

بسته `qownnotes` که توسط [پروژه سولوس](https://getsol.us/) نگهداری می شود، موجود است.

می توانید آن را با تایپ عبارت زیر نصب کنید:

```bash
sudo eopkg install qownnotes
```

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، بسته‌های لازم Secret Service را نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای GNOME و سایر محیط‌های دسکتاپ مبتنی بر Secret Service:

```bash
sudo eopkg install gnome-keyring libsecret seahorse
```

برای KDE Plasma، بستهٔ پشتیبانی از KWallet را از مخزن‌های پیکربندی‌شده نصب کنید.

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
