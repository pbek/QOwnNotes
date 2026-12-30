# اسکریپت نویسی در QOwnNotes

اسکریپت QOwnNotes اغلب در [پرونده های Qt QML](https://doc.qt.io/qt-5/qtqml-index.html) به صورت **JavaScript** است.

```js
import QtQml 2.0
import QOwnNotesTypes 1.0

Script {
    /**
     * Will be run when the scripting engine initializes
     */
    function init() {
        script.log("Hello world!");
    }
}
```

## Create or edit a local script

Open **Settings → Scripting → Add script → New script…** to write a QML script without leaving QOwnNotes.

![Create a local script dialog showing the note-properties template in the syntax-highlighted QML editor](/screenshots/screenshot-local-script.webp)

1. Choose a **Template**. **Blank script** gives you a minimal starting point. **Add properties to new notes** sets `status` to `draft` and `created` to today's date when those properties are missing. **Change the name of new notes** prefixes new note headings with the current date.
2. Enter a **File name** and edit the code. The editor highlights QML syntax and shows line numbers. Click **Check syntax** to check your changes without running the script.
3. Click **Create script**. QOwnNotes adds `.qml`, saves the file in the `local-scripts` data folder shown under **Save to**, and adds the script to the list. New scripts start disabled. Check the box next to your script to enable it, then create a note to try either example.

Use **Add script → Open local scripts folder** to find the source file.

To use a QML file from somewhere else, choose **Add existing local script…**. Select a local script and click **Edit source…** to make changes. Saving an enabled script reloads the scripting engine. Scripts installed from the repository are managed separately and cannot be edited here.

To adapt the examples, see the [`onNewNote` hook](hooks.md#onnewnote) and the [`Note` property methods](classes.md#note-front-matter).

::: tip
Take a look at the [example scripts](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples) to get started fast.
:::

## مخزن اسکریپت

In the **Scripting settings** you can also install scripts directly from the [**Script repository**](https://github.com/qownnotes/scripts). یک برنامه تحت وب با میزبانی انجمن برای جستجوی اسکریپت ها در [beurt.github.io/QOwnNoteScriptsList](https://beurt.github.io/QOwnNoteScriptsList/) موجود است.

در مورد مسائل، سؤالات یا درخواست های مهم مربوط به اسکریپت ها از **مخزن اسکریپت** لطفاً یک مسئله را در [صفحه مسائل مخزن اسکریپت QOwnNotes](https://github.com/qownnotes/scripts/issues) باز کنید.

::: tip
در صورت تمایل جهت پیشنهاد یک اسکریپت برای **مخزن اسکریپت**، لطفاً دستورالعمل های مندرج در [مخزن اسکریپت QOwnNotes](https://github.com/qownnotes/scripts) را دنبال کنید.
:::

در صورت نیاز به دسترسی برای عملکرد معینی در QOwnNotes یا داشتن سؤال و ایده ای، لطفاً یک مسئله را در [صفحه مسائل QOwnNotes](https://github.com/pbek/QOwnNotes/issues) باز کنید.

::: tip
For logging, you can use the `script.log()` command to log to the _Log panel_, which you can turn on in the _Window / Panels_ menu.
:::
