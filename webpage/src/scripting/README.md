# QOwnNotes Scripting

A QOwnNotes script is mostly **JavaScript** in [Qt QML files](https://doc.qt.io/qt-5/qtqml-index.html).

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

Open **Settings → Scripting → Add script → New script…**. Start with a blank
script or choose an example that adds properties to new notes or changes their
headlines. The editor supports QML syntax highlighting, line numbers, and a
**Check syntax** action that does not run the script.

New scripts are saved in the application's `local-scripts` data folder
and start disabled. Check the box next to a script to enable it. To find its
source file, use **Add script → Open local scripts folder**.

To use a QML file from somewhere else, choose **Add existing local script…**.
Select a local script and click **Edit source…** to make changes. Saving an
enabled script reloads the scripting engine. Scripts installed from the
repository are managed separately and cannot be edited here.

::: tip
Take a look at the [example scripts](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples)
to get started fast.
:::

## Script repository

In the **Scripting settings** you can also install scripts directly from the [**Script repository**](https://github.com/qownnotes/scripts).
There is a community hosted web-application to search for scripts on [beurt.github.io/QOwnNoteScriptsList](https://beurt.github.io/QOwnNoteScriptsList/).

For issues, questions or feature requests for scripts from the **Script repository** please open
an issue on the [QOwnNotes script repository issue page](https://github.com/qownnotes/scripts/issues).

::: tip
If you want to propose a script for the **Script repository** please follow the
instructions at [QOwnNotes script repository](https://github.com/qownnotes/scripts).
:::

If you need access to a certain functionality in QOwnNotes or have
questions or ideas please open an issue on the [QOwnNotes issue page](https://github.com/pbek/QOwnNotes/issues).

::: tip
For logging, you can use the `script.log()` command to log to the _Log panel_,
which you can turn on in the _Window / Panels_ menu.
:::
