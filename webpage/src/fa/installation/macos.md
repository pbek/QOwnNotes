# نصب در سیستم عامل مکینتاش

آخرین **دیسک ایمیج سیستم عامل مکینتاش** را از [انتشارهای QOwnNotes در گیت هاب](https://github.com/pbek/QOwnNotes/releases) بارگیری کرده، آن را باز کنید و اپ **QOwnNotes** را به **پوشه برنامه** خود بکشید.

بار اول برای باز کردن QOwnNotes روی برنامه کلیک راست کنید و **Open** را بزنید.

نسخهٔ `QOwnNotes.dmg` در GitHub یک **پروندهٔ اجرایی یونیورسال** است که با **Qt6** ساخته شده است. برای اجرای نسخهٔ یونیورسال به macOS 13 (Ventura) یا جدیدتر نیاز دارید.

نسخهٔ قدیمی Qt5 با نام `QOwnNotesQt5.dmg` در دسترس است. در این نسخه نمی‌توانید از به‌روزرسان داخلی استفاده کنید، بنابراین باید نسخه‌های جدید را دستی بارگیری کنید.

::: warning
اگر پیام خطای `QOwnNotes.app cannot be opened because the developer cannot be verified` را می‌بینید، به **تنظیمات امنیتی** macOS بروید و روی `Open anyway` کلیک کنید.

برای برداشتن نشان قرنطینه از برنامه، می‌توانید دستور زیر را نیز در پایانه اجرا کنید:

```bash
xattr -r -d com.apple.quarantine /Applications/QOwnNotes.app
```

:::

::: tip
برنامه با **به‌روزرسان داخلی** خود به‌روز می‌شود. آخرین نسخه را می‌توانید در گوشهٔ پایین سمت راست برنامه ببینید.
:::

## هوم برو

Homebrew در ۱ سپتامبر ۲۰۲۶ [بستهٔ رسمی cask برای QOwnNotes](https://formulae.brew.sh/cask/qownnotes) را غیرفعال کرد، زیرا این بسته بررسی‌های Gatekeeper را با موفقیت پشت سر نگذاشت. برای نصب مستقیم، از تصویر دیسک GitHub که در بالا آمده است استفاده کنید.

[مخزن شخص ثالث Open Tap](https://github.com/open-tap/homebrew-casks) یک بستهٔ cask ارائه می‌دهد که تصویر دیسک را از GitHub بارگیری می‌کند و نشان قرنطینهٔ macOS را در روند نصب برمی‌دارد:

```bash
brew install --cask open-tap/casks/qownnotes
```

## Nix

می‌توانید QOwnNotes را با [مدیر بستهٔ Nix](https://wiki.nixos.org/wiki/Nix_package_manager) نیز به‌صورت بومی روی macOS در **x86 و Apple Silicon** نصب کنید؛ به [نصب با Nix](./nix.md) مراجعه کنید.

::: tip
برای دریافت آخرین نسخهٔ QOwnNotes بهتر است از کانال NixOS Unstable استفاده کنید.
:::
