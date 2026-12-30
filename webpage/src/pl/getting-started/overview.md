# Przegląd

<ScreenshotCarousel />

<v-divider />

**Q** dla [frameworka Qt](https://www.qt.io/) używanego  
**Own**, ponieważ jesteś właścicielem własnych notatek  
**Notes** dotyczące notatek, które robisz

<v-divider />

[QOwnNotes](https://www.qownnotes.org/) to **open source** (GPL) zwykły plik tekstowy **notatka notowań** aplikacja dla **GNU / Linux**, **macO ** i **Windows**, który (opcjonalnie) współpracuje z [**aplikacją do notatek**](https://github.com/nextcloud/notes) z [Nextcloud](https://nextcloud.com/) i [ownCloud](https://owncloud.org/).

::: tip
Dołącz do naszej [grupy na Telegramie](https://t.me/QOwnNotes), aby dyskutować, uczyć się i nawiązywać kontakty ze społecznością QOwnNotes.
:::

[Zrozum pojęcie QOwnNotes](concept.md)

## Funkcje

- Możesz korzystać z **istniejących plików tekstowych lub plików Markdown** bez konieczności importowania.
- QOwnNotes jest napisany w C++ i zoptymalizowany pod kątem **niskiego zużycia zasobów** (bez aplikacji Electron, która wymaga dużej ilości procesora i pamięci)
- **Import z Evernote i Joplin**
- **Zgodność** z aplikacją [Notes](https://apps.nextcloud.com/apps/notes) dla **Nextcloud / ownCloud**, aplikacjami **mobilnymi** i Nextcloud Text.
- Twórz **karty [Nextcloud Deck](https://apps.nextcloud.com/apps/deck)** i dodawaj do nich linki w notatkach.
- Obsługa **udostępniania notatek** na własnym serwerze **ownCloud** / **Nextcloud**.
- Zarządzaj **listami zadań** w Nextcloud / ownCloud (**Nextcloud Tasks** albo **Tasks Plus** / **Calendar Plus**) lub synchronizuj zadania z innym **serwerem CalDAV**.
- Starsze **wersje** notatek można **przywrócić** z serwera **Nextcloud / ownCloud**.
- **Notatki z kosza** można **przywrócić** z serwera **Nextcloud / ownCloud**.
  - Dostępne są również **kosz lokalny** i **kosz systemowy**.
- Aplikacja **wykrywa** **zewnętrzne zmiany** plików notatek i przeładowuje notatki lub ich listę.
- Obsługa **hierarchicznych tagów notatek** i **podfolderów notatek**.
  - Możesz przenosić i porządkować podfoldery wraz z aktualizacją linków oraz wybierać, które podfoldery są widoczne.
- Opcjonalne **linki do notatek w stylu wiki**, takie jak `[[Note]]`, z autouzupełnianiem, kotwicami nagłówków, aliasami, linkami zwrotnymi i obsługą refaktoryzacji.
- [**Osadzenia notatek**](markdown.md#note-embeds), takie jak `![[Note]]` i `![[Note#Heading]]`, wyświetlają treść źródłową w podglądzie Markdown niezależnie od obsługi linków w stylu wiki. Umieść osadzenie w osobnym wierszu lub wybierz notatkę albo nagłówek za pomocą polecenia **Wstaw → Osadź notatkę…**. Przejdź do źródła za pomocą linku, aby edytować osadzoną treść.
- Opcjonalne **szyfrowanie** notatek z użyciem wbudowanego AES-256 lub własnych metod, takich jak **[Keybase.io](https://keybase.io/)** ([encryption-keybase.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-keybase.qml)) albo **PGP** ([encryption-pgp.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-pgp.qml)).
- **Folder notatek** można **wybrać dowolnie**. Można też korzystać z kilku folderów.
- W notatkach można **wyszukiwać fragmenty słów**, a wyniki są podświetlane w tekście.
- [**Rozszerzenie przeglądarki**](browser-extension.md) umożliwia **tworzenie notatek z zaznaczonego tekstu**, **robienie zrzutów ekranu** i **zarządzanie zakładkami**.
- [**Sprawdzanie pisowni**](../editor/spellchecking.md) oraz opcjonalna obsługa [**LanguageTool**](../editor/languagetool.md), [**Harper**](../editor/harper.md) i [**Markdown LSP**](../editor/markdownlsp.md) (np. [Marksman](https://github.com/artempyanykh/marksman) do uzupełniania i diagnostyki lub [Rumdl](https://github.com/rvben/rumdl) do sprawdzania Markdown).
- **Tryb przenośny** umożliwia korzystanie z QOwnNotes z pamięci USB.
- **Obsługa skryptów** i internetowe [**repozytorium skryptów**](https://github.com/qownnotes/scripts), z którego można je instalować bezpośrednio w aplikacji.
- Wbudowana **obsługa AI** z integracją skryptową usług takich jak **OpenAI** i **Groq**.
  - Wbudowany **serwer MCP** umożliwia zewnętrznym agentom AI bezpieczne wyszukiwanie i pobieranie notatek.
- **Tryb Vim**
- **[Aplikacja internetowa](web-app.md)** pozwala **wstawiać zdjęcia z telefonu** do bieżącej notatki w QOwnNotes na komputerze.

## Wygląd zewnętrzny

- **Podświetlanie przecen** notatek i **tryb podglądu przecen**
  - Dostępne są **podglądy obrazów w tekście**, **zwijanie sekcji według nagłówków Markdown** i opcjonalne ukrywanie znaczników formatowania Markdown.
- Obsługa **ciemnego motywu** z natychmiastowym przełączaniem i własnymi **trybami kolorów**, z których każdy ma osobny **kolor akcentu**.
- **Obsługa motywów** **podświetlania składni Markdown**.
- [Panele](/panels/) można przestawiać, odłączać i układać w stosy, by dopasować obszar roboczy do swoich potrzeb.
- Obsługa **ikon motywów freedesktop**, możesz używać QOwnNotes ze swoimi **natywnymi ikonami pulpitu** oraz ze swoim ulubionym **ciemnym motywem pulpitu**
- **Tryb bez rozpraszania uwagi**, **Tryb pełnoekranowy** i **Tryb maszyny do pisania**
- **Numery wierszy**
- **Zaznaczanie blokowe** i inne zaawansowane funkcje edytora.
- Obsługa **globalnych skrótów klawiaturowych w Waylandzie**.
- **Różnice** między bieżącą notatką a wersją zmienioną poza aplikacją są **wyświetlane** w oknie dialogowym.

## Języki

- **Dostępne w ponad 60 różnych językach**, takich jak angielski, niemiecki, francuski, polski, chiński, japoński, rosyjski, portugalski, węgierski, holenderski i hiszpański
  - [Twoja pomoc](../contributing/translation.md) jest bardzo ceniona w ulepszaniu tych tłumaczeń lub w tłumaczeniu QOwnNotes na więcej języków

<style>
.v-divider {
  margin: 20px;
}

.sheet {
  position: absolute;
  bottom: 50px;
  background-color: rgba(0,0,0, 0.5);
  color: white;
  text-align: center;
  display: flex;
  align-items:center;
  justify-content:center;
  height: 50px;
  width: 100%;
}

.v-window__next {
  right: 0;
}

@media (max-width: 500px) {
  .v-carousel {
    height: 400px!important;
  }
}

@media (max-width: 350px) {
  .v-carousel {
    height: 250px!important;
  }
}

@media (max-width: 200px) {
  .v-carousel {
    height: 150px!important;
  }
}
</style>
