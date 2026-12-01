# Command line interface parameters

You can use these parameters on the command line interface (CLI) to control
the behavior of the application:

| Parameter                            | Description                                                                                                                                |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------ |
| `--help`                             | Shows the help screen                                                                                                                      |
| `--version`                          | Prints out the version number of the application                                                                                           |
| `--portable`                         | Runs the application in portable mode                                                                                                      |
| `--clear-settings`                   | Clears the settings and runs the application                                                                                               |
| `--dump-settings`                    | Prints out a dump of the settings and other information about the application and environment in GitHub Markdown and exits the application |
| `--session <name>`                   | Runs the application in a different context for settings and internal files                                                                |
| `--allow-multiple-instances`         | Allows multiple instances of QOwnNotes to be started even if disallowed in the settings                                                    |
| `--startup-timing`                   | Prints a startup timing summary to standard error when opening a new main window                                                           |
| `--action <name>`                    | Triggers a menu action after the application was started (see below)                                                                       |
| `--completion <shell>`               | Generate shell completion code. Supports `fish`, `bash`.                                                                                   |
| `--decrypt-note <file>`              | Prints the decrypted text of an encrypted note file to the command line and exits                                                          |
| `--decrypt-note-password <password>` | Provides the password for `--decrypt-note` instead of prompting for it                                                                     |

::: tip
If you run into troubles with your installation of QOwnNotes you may want start
the application with fresh settings without losing your current settings by using
the `--session` parameter.

```bash
QOwnNotes --session test
```

:::

You may run the application on the command line interface differently on
different operating systems:

| Operating system | Command                                                |
| ---------------- | ------------------------------------------------------ |
| Linux            | `QOwnNotes` (or `qownnotes` if installed as snap)      |
| macOS            | `/Applications/QOwnNotes.app/Contents/MacOS/QOwnNotes` |
| Windows          | `QOwnNotes.exe`                                        |

::: tip
To directly copy the settings dump to the clipboard to post in a
[GitHub issue](https://github.com/pbek/QOwnNotes/issues) you can use `xclip`
or `xsel` on Linux, `pbcopy` on macOS and `clip` on Windows:

```bash
# Copy the settings dump to the clipboard with xclip on Linux
QOwnNotes --dump-settings | xclip -selection clipboard

# Copy the settings dump to the clipboard with xsel on Linux
QOwnNotes --dump-settings | xsel --clipboard

# Copy the settings dump to the clipboard with pbcopy on macOS
QOwnNotes --dump-settings | pbcopy

# Copy the settings dump to the clipboard with clip on Windows
QOwnNotes --dump-settings | clip
```

:::

## Diagnose slow startup

Quit QOwnNotes, then start it from a terminal:

```bash
QOwnNotes --startup-timing
```

Share only the line starting with `QOwnNotes startup timing (ms):` when reporting
a slow launch. It contains phase durations and the total elapsed time from
application entry until QOwnNotes shows its main window. It does not include
note names, paths, or contents, and does not measure when the desktop first
paints the window.

`note-index` is the total time spent indexing. The `index-scan`,
`index-file-read`, `index-db`, and `index-other` fields break that total down
into directory enumeration, reading note contents, database work, and the
remaining indexing work, respectively.

## Print decrypted encrypted note text

With the parameter `--decrypt-note <file>` you can print the decrypted text of an
encrypted note file to the command line. If no password is provided, QOwnNotes
will ask for it on the command line.

```bash
QOwnNotes --decrypt-note secret.md
```

You can also provide the password directly with `--decrypt-note-password`:

```bash
QOwnNotes --decrypt-note secret.md --decrypt-note-password "my password"
```

::: warning
Providing passwords as command line parameters can expose them in your shell
history or process list. Prefer the password prompt if this is a concern.
:::

## Trigger menu actions after startup

With the parameter `--action <name>` you can trigger menu actions after the application was started.

For example to open the todo list dialog after startup use:

```bash
QOwnNotes --action actionShow_Todo_List
```

::: tip
You can get the object names of the menu action from
[mainwindow.ui](https://github.com/pbek/QOwnNotes/blob/main/src/mainwindow.ui).
Just search for the English menu title. Note that these texts can change over time.
:::

To trigger [scripting actions](../scripting/methods-and-objects.md#registering-a-custom-action)
use `customAction_` followed by the identifier of the custom action.
The identifier of the custom action is the first parameter of the `script.registerCustomAction`
call in the script.

For example to run the custom action `myAction` start QOwnNotes like this:

```bash
QOwnNotes --action customAction_myAction
```

::: tip
If you run QOwnNotes a second time with the action parameter and only have allowed
one application instance, then the menu action will be triggered in the first instance.
:::
