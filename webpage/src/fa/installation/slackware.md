# نصب در لینوکس اسلکویر

## Slackware 15.0

ابتدا [Qt 6 از SlackBuilds.org](https://slackbuilds.org/repository/15.0/libraries/qt6/) را همراه با وابستگی‌های لازم نصب کنید.

سپس مخزن SlackBuilds مربوط به QOwnNotes را دریافت کنید و برنامه را بسازید.

```bash
cd /tmp
git clone https://github.com/pbek/qownnotes-slackbuilds.git
cd qownnotes-slackbuilds/15.0/qownnotes
./dobuild.sh
```

پس از آن می توانید بسته ایجاد شده را با `installpkg` نصب کنید.

[اسلکبیلدز QOwnNotes در گیت هاب](https://github.com/pbek/qownnotes-slackbuilds/)

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، یکی از پیاده‌سازی‌های Secret Service را نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای GNOME و سایر محیط‌های مبتنی بر Secret Service، بسته‌های `gnome-keyring`، `libsecret` و `seahorse` را از مخزن‌های Slackware یا SlackBuilds نصب کنید.

برای KDE Plasma، بستهٔ پشتیبانی از KWallet، مانند `kwalletmanager`، را نصب کنید.

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
