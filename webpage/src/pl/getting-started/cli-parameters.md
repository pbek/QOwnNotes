# Argumenty interfejsu wiersza poleceń

Możesz użyć tych parametrów w interfejsie wiersza poleceń (CLI), aby kontrolować zachowanie aplikacji:

| Parametr                                   | Opis                                                                                                                          |
| ------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------- |
| `--help`                                   | Wyświetla ekran pomocy                                                                                                        |
| `--version`                                | Wyświetla numer wersji aplikacji                                                                                              |
| `--portable`                               | Uruchamia aplikację w trybie przenośnym                                                                                       |
| `--clear-settings`                         | Czyści ustawienia i uruchamia aplikację                                                                                       |
| `--dump-settings`                          | Wyświetla zrzut ustawień i innych informacji o programie i środowisku w formacie GitHub Markdown, a następnie zamyka program. |
| `--session <name>`                   | Uruchamia aplikację w innym kontekście – dotyczy ustawień i plików wewnętrznych.                                              |
| `--allow-multiple-instances`               | Pozwala na uruchomienie kilku instancji QOwnNotes, nawet jeśli jest to niedozwolone w ustawieniach.                           |
| `--startup-timing`                         | Prints a startup timing summary to standard error when opening a new main window                                              |
| `--action <name>`                    | Uruchamia akcję menu po uruchomieniu aplikacji (patrz poniżej)                                                                |
| `--completion <shell>`               | Generate shell completion code. Supports `fish`, `bash`.                                                                      |
| `--decrypt-note <file>`              | Prints the decrypted text of an encrypted note file to the command line and exits                                             |
| `--decrypt-note-password <password>` | Provides the password for `--decrypt-note` instead of prompting for it                                                        |

::: tip
Jeśli napotkasz problemy z instalacją QOwnNotes, możesz uruchomić aplikację ze świeżymi ustawieniami bez utraty bieżących ustawień, używając parametru `--session`.

```bash
QOwnNotes --session test
```

:::

Możesz uruchomić aplikację poprzez wiersz poleceń na różnych systemach operacyjnych:

| System operacyjny | Komenda                                                     |
| ----------------- | ----------------------------------------------------------- |
| Linux             | `QOwnNotes` (lub `qownnotes` jeśli zainstalowany jako snap) |
| macOS             | `/Applications/QOwnNotes.app/Contents/MacOS/QOwnNotes`      |
| Windows           | `QOwnNotes.exe`                                             |

::: tip
To directly copy the settings dump to the clipboard to post in a [GitHub issue](https://github.com/pbek/QOwnNotes/issues) you can use `xclip` or `xsel` on Linux, `pbcopy` on macOS and `clip` on Windows:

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

Share only the line starting with `QOwnNotes startup timing (ms):` when reporting a slow launch. It contains phase durations and the total elapsed time from application entry until QOwnNotes shows its main window. It does not include note names, paths, or contents, and does not measure when the desktop first paints the window.

`note-index` is the total time spent indexing. The `index-scan`, `index-file-read`, `index-db`, and `index-other` fields break that total down into directory enumeration, reading note contents, database work, and the remaining indexing work, respectively.

## Print decrypted encrypted note text

With the parameter `--decrypt-note <file>` you can print the decrypted text of an encrypted note file to the command line. If no password is provided, QOwnNotes will ask for it on the command line.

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

## Wyzwalaj akcje menu po uruchomieniu

Za pomocą parametru `--action <name>` możesz wywołać akcje menu po uruchomieniu aplikacji.

Na przykład, aby otworzyć okno dialogowe listy rzeczy do zrobienia po uruchomieniu, użyj:

```bash
QOwnNotes --action actionShow_Todo_List
```

::: Wskazówka You can get the object names of the menu action from [mainwindow.ui](https://github.com/pbek/QOwnNotes/blob/main/src/mainwindow.ui). Po prostu wyszukaj tytuł menu w języku angielskim. Pamiętaj, że te teksty mogą się zmieniać w czasie.
:::

Aby uruchomić [działania skryptowe](../scripting/methods-and-objects.md#registering-a-custom-action) użyj `customAction_`, po którym następuje identyfikator akcji niestandardowej. Identyfikator akcji niestandardowej jest pierwszym parametrem wywołania `script.registerCustomAction` w skrypcie.

Na przykład, aby uruchomić niestandardową akcję `myAction`, uruchom QOwnNotes w ten sposób:

```bash
QOwnNotes --action customAction_myAction
```

::: tip
Jeśli uruchomisz QOwnNotes po raz drugi z parametrem akcji i zezwolisz tylko na jedną instancję aplikacji, akcja menu zostanie wyzwolona w pierwszej instancji.
:::
