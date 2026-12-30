# Opdrachtregel-interface-parameters

U kunt deze parameters op de opdrachtregelinterface (CLI) gebruiken om het gedrag van de toepassing te regelen:

| Parameter                                  | Beschrijving                                                                                                                        |
| ------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------- |
| `--help`                                   | Toont het helpscherm                                                                                                                |
| `--version`                                | Drukt het versienummer van de applicatie af                                                                                         |
| `--portable`                               | Start de applicatie in draagbare modus                                                                                              |
| `--clear-settings`                         | Wist de instellingen en start de applicatie                                                                                         |
| `--dump-settings`                          | Print een dump van de instellingen en andere informatie over de applicatie en omgeving in GitHub Markdown en sluit de applicatie af |
| `--session <name>`                   | Voert de applicatie uit in een andere context voor instellingen en interne bestanden                                                |
| `--allow-multiple-instances`               | Maakt het mogelijk om meerdere exemplaren van QOwnNotes te starten, zelfs als dit niet is toegestaan in de instellingen             |
| `--startup-timing`                         | Prints a startup timing summary to standard error when opening a new main window                                                    |
| `--action <name>`                    | Activeert een menuactie nadat de applicatie is gestart (zie hieronder)                                                              |
| `--completion <shell>`               | Genereer shell-voltooiingscode. Met ondersteuning voor `fish`, `bash`.                                                              |
| `--decrypt-note <file>`              | Prints the decrypted text of an encrypted note file to the command line and exits                                                   |
| `--decrypt-note-password <password>` | Provides the password for `--decrypt-note` instead of prompting for it                                                              |

::: tip
Als u problemen ondervindt met uw installatie van QOwnNotes, wilt u misschien de toepassing starten met nieuwe instellingen zonder uw huidige instellingen te verliezen door de parameter `--session` te gebruiken.

```bash
QOwnNotes --session test
```

:::

U kunt de toepassing op de opdrachtregelinterface op verschillende besturingssystemen op verschillende manieren uitvoeren:

| Besturingssysteem | Opdracht                                                     |
| ----------------- | ------------------------------------------------------------ |
| Linux             | `QOwnNotes` (of `qownnotes` indien geïnstalleerd als module) |
| macOS             | `/Applications/QOwnNotes.app/Contents/MacOS/QOwnNotes`       |
| Windows           | `QOwnNotes.exe`                                              |

::: tip
Om de instellingendump rechtstreeks naar het klembord te kopiëren en dit te gebruiken bij de melding van een [GitHub-probleem](https://github.com/pbek/QOwnNotes/issues) kunt u `xclip</1 gebruiken>
of xsel` op Linux, `pbcopy` op macOS en `clip` op Windows:

```bash
# Kopieer de instellingendump naar het klembord met xclip op Linux
QOwnNotes --dump-settings | xclip -selection clipboard

# Kopieer de instellingen dump naar het klembord met xsel op Linux
QOwnNotes --dump-settings | xclip -selection clipboard

# Kopieer de instellingendump naar het klembord met pbcopy op macOS
QOwnNotes --dump-settings | pbcopy

# Kopieer de instellingendump naar het klembord met clip op Windows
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

## Menuacties activeren na opstarten

Met de parameter `--action <name>` kunt u menuacties activeren nadat de applicatie is gestart.

Gebruik bijvoorbeeld om het dialoogvenster met de takenlijst te openen na het opstarten:

```bash
QOwnNotes --action actionShow_Todo_List
```

::: tip
U kunt de objectnamen van de menuactie ophalen van [hoofdvenster.ui](https://github.com/pbek/QOwnNotes/blob/main/src/mainwindow.ui). Zoek gewoon naar de Engelse menutitel. Houd er rekening mee dat deze teksten in de loop van de tijd kunnen veranderen.
:::

Om [scriptacties](../scripting/methods-and-objects.md#registering-a-custom-action) te activeren, gebruikt u `customAction_` gevolgd door de identifier van de aangepaste actie. De id van de aangepaste actie is de eerste parameter van de `script.registerCustomAction`-aanroep in het script.

Om bijvoorbeeld de aangepaste actie `myAction` uit te voeren, start u QOwnNotes als volgt:

```bash
QOwnNotes --action customAction_myAction
```

::: tip
Als u QOwnNotes een tweede keer uitvoert met de actieparameter en slechts één toepassingsinstantie hebt toegestaan, wordt de menuactie in eerste instantie geactiveerd.
:::
