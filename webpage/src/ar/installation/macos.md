# التثبيت على ماك أو إس

قم بتنزيل **صورة قرص macOS** الأخيرة من [إصدارات QOwnNotes على GitHub](https://github.com/pbek/QOwnNotes/releases)، وافتحها واسحب تطبيق **QOwnNotes** إلى **مجلد تطبيقاتك**.

في المرة الأولى، ستحتاج إلى النقر بزر الفأرة الأيمن على التطبيق والنقر على **فتح (Open)** لفتح QOwnNotes.

إصدار GitHub ‏`QOwnNotes.dmg` هو **ملف تنفيذي شامل** مبني باستخدام **Qt6**. لتشغيل الملف التنفيذي الشامل، يلزم macOS 13 (Ventura) أو أحدث.

الإصدار القديم المبني باستخدام Qt5 متاح باسم `QOwnNotesQt5.dmg`. لا يدعم هذا الإصدار أداة التحديث المدمجة، لذا عليك تنزيل الإصدارات الجديدة يدويًا.

::: warning
إذا ظهرت رسالة الخطأ `QOwnNotes.app cannot be opened because the developer cannot be verified`، فافتح **إعدادات الأمان** في macOS واضغط على `Open anyway`.

لإزالة علامة العزل عن التطبيق، يمكنك أيضًا تشغيل الأمر التالي في الطرفية:

```bash
xattr -r -d com.apple.quarantine /Applications/QOwnNotes.app
```

:::

::: tip
يحدّث التطبيق نفسه باستخدام **أداة التحديث المدمجة**. يمكنك رؤية أحدث إصدار في الزاوية السفلية اليمنى من التطبيق.
:::

## Homebrew

عطّل Homebrew [حزمة cask الرسمية لـ QOwnNotes](https://formulae.brew.sh/cask/qownnotes) في 1 سبتمبر 2026 لأنها لم تجتز فحوصات Gatekeeper. للتثبيت مباشرةً، استخدم صورة القرص من GitHub المذكورة أعلاه.

يوفّر [مستودع Open Tap التابع لجهة خارجية](https://github.com/open-tap/homebrew-casks) حزمة cask تنزّل صورة القرص من GitHub وتزيل علامة العزل في macOS ضمن عملية التثبيت:

```bash
brew install --cask open-tap/casks/qownnotes
```

## Nix

كذلك يمكنك تثبيت QOwnNotes عبر [مدير الحزم Nix](https://wiki.nixos.org/wiki/Nix_package_manager) على ماك&nbsp;أو&nbsp;إس **على x86 و&nbsp;Apple&nbsp;Silicon**؛ انظر [التثبيت عبر Nix](./nix.md).

::: tip
استخدم قناة NixOS Unstable للحصول على أحدث إصدار من QOwnNotes.
:::
