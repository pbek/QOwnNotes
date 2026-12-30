# Zapisane widoki właściwości

Panel **Zapisane widoki właściwości** wyświetla notatki z bieżącego folderu, w tym z jego zindeksowanych
podfolderów, w tabelach wielokrotnego użytku. Możesz określić, które
[właściwości notatki](note-properties.md) mają być widoczne jako kolumny, filtrować według ich wartości
i ustawić kolejność sortowania. Otwórz panel przez **Okno → Panele → Pokaż panel zapisanych widoków
właściwości**. Panel jest domyślnie dokowany po lewej stronie, chyba że zapisany układ umieszcza go
gdzie indziej.

![Panel Zapisane widoki właściwości z trzema szkicami posortowanymi według priorytetu, ze stanami i datami przeglądu](/screenshots/panels/saved-property-views.webp)

Aby utworzyć pokazany wyżej widok **Draft notes**, najpierw dodaj właściwości `status`, `priority`
i `review-date` do kilku notatek w panelu właściwości notatki.
Ustaw `draft` jako stan notatek, które mają się pojawić w widoku, a priorytety zapisz jako liczby,
aby sortowanie było numeryczne.

1. Kliknij **Nowy** i wpisz nazwę `Draft notes`.
2. Zaznacz kolumny `status`, `priority` i `review-date`. Przeciągnij kolumny, aby zmienić ich kolejność.
3. Sortuj według `priority` i pozostaw opcję **Malejąco** odznaczoną.
4. Kliknij **Dodaj filtr** i ustaw dla `status` warunki **Równa się**, **Tekst**, `draft`.
5. Kliknij **Zapisz**.

Użyj listy rozwijanej, aby przełączyć widok. Aby otworzyć notatkę, kliknij dwukrotnie jej wiersz lub wybierz go i naciśnij
**Enter**. **Edytuj** zmienia wybrany widok, a **Usuń** usuwa
sam widok bez usuwania notatek.

Aby zmienić wartość bez otwierania notatki, zaznacz komórkę właściwości i naciśnij
**F2** lub kliknij **Edytuj właściwość**. Możesz też wybrać **Edytuj właściwość** z menu kontekstowego
komórki. Możesz edytować istniejące wartości tekstowe, liczbowe, logiczne, daty i listy. W przypadku list możesz dodawać, edytować i usuwać poszczególne elementy,
a także zmieniać ich kolejność. Za pomocą [panelu właściwości notatki](note-properties.md) możesz dodać brakującą właściwość,
zmienić nazwę istniejącej
lub zmienić jej typ.

Zapis zmienia nagłówek YAML notatki. Definicja widoku pozostaje bez zmian. Wiersz może się przesunąć lub zniknąć,
jeśli nowa wartość zmienia jego miejsce w kolejności sortowania lub przestaje spełniać
warunki filtrów. Anulowanie pozostawia notatkę bez zmian. Notatek tylko do odczytu i notatek z niezapisanymi zmianami
nie można edytować z widoku.

Wszystkie warunki filtrów muszą być spełnione. Porównanie równości tekstu rozróżnia wielkość liter; operator **Zawiera**
nie rozróżnia wielkości liter. Liczby i daty są porównywane według wartości, a brakujące wartości trafiają na koniec.
Zaszyfrowane notatki są pomijane, a nieobsługiwane nagłówki nie pasują do
filtrów właściwości.

Definicje widoków są zapisywane w pliku `notes.sqlite` w folderze notatek,
a nie w samych notatkach. Jeśli synchronizujesz tę bazę i dwie kopie różnią się definicją widoku, QOwnNotes
zachowa kopię bazy będącą w konflikcie zamiast wybierać jedną wersję. Zaktualizuj wszystkie instalacje desktopowe QOwnNotes synchronizujące folder,
zanim zaczniesz polegać na tym zabezpieczeniu.
Starsze wersje scalają wyłącznie tagi.
