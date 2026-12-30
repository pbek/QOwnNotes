# نصب به صورت فلت پک

یک فلت پک نگهداری شده جمعی `org.qownnotes.QOwnNotes` در [فلت هاب](https://flathub.org/apps/details/org.qownnotes.QOwnNotes) موجود می باشد.

می توانید آن را با تایپ عبارت زیر نصب کنید:

```bash
flatpak remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install flathub org.qownnotes.QOwnNotes
```

پس از آن می‌توانید QOwnNotes را با فرمان `flatpak run org.qownnotes.QOwnNotes` اجرا کنید.

::: tip
اطلاعات مشکلات بستهٔ Flatpak را در [بخش مسائل بستهٔ Flatpakِ QOwnNotes](https://github.com/flathub/org.qownnotes.QOwnNotes/issues) گزارش کنید.
:::

::: tip
اگر QOwnNotes پیام `Could not write secret to keychain` را ثبت کرد، بسته‌های لازم Secret Service را روی سیستم میزبان نصب کنید و نشست دسکتاپ را دوباره راه‌اندازی کنید.

برای GNOME و سایر محیط‌های دسکتاپ مبتنی بر Secret Service، بسته‌های `gnome-keyring`، `libsecret` و `seahorse` را نصب کنید.

برای KDE Plasma، بستهٔ پشتیبانی از KWallet، مانند `kwalletmanager`، را نصب کنید.

اگر دسته‌کلید محیط دسکتاپ در دسترس نباشد، QOwnNotes از روش قدیمی رمزگذاری استفاده می‌کند.
:::
