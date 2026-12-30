# QOwnNotes 스크립팅

QOwnNotes 스크립트는 대부분 [Qt QML 파일](https://doc.qt.io/qt-5/qtqml-index.html)의 **JavaScript** 입니다.

```js
import QtQml 2.0
import QOwnNotesTypes 1.0

Script {
    /**
     * 스크립트 엔진이 초기화될 때 실행됩니다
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
[빠른 시작](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples)을 위한 예제 스크립트를 살펴보십시오.
:::

## 스크립트 저장소

**스크립트 설정**에서 [**스크립트 저장소**](https://github.com/qownnotes/scripts)에서 직접 스크립트를 설치할 수도 있습니다. [beurt.github.io/QOwnNoteScriptsList](https://beurt.github.io/QOwnNoteScriptsList/)에서 스크립트를 검색할 수 있는 커뮤니티 호스팅 웹 응용 프로그램이 있습니다.

**스크립트 저장소 **의 스크립트에 대한 문제, 질문 또는 기능 요청은 [QOwnNotes 스크립트 저장소 문제 페이지](https://github.com/qownnotes/scripts/issues)에서 문제를 여십시오.

::: tip
**스크립트 저장소**에 대한 스크립트를 제안하려면 [QOwnNotes 스크립트 저장소](https://github.com/qownnotes/scripts)의 지침을 따르십시오.
:::

QOwnNotes의 특정 기능에 대한 액세스가 필요하거나 질문이나 아이디어가 있는 경우 [QOwnNotes 문제 페이지](https://github.com/pbek/QOwnNotes/issues)에서 문제를 여십시오.

::: tip
로깅을 위해 `script.log()` 명령을 사용하여 _로그 패널_에 로깅할 수 있으며, 이는 _창 / 패널_ 메뉴에서 켤 수 있습니다.
:::
