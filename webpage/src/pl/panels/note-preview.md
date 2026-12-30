# Podgląd notatki

**Podgląd notatki** pokazuje wyrenderowaną wersję aktywnej notatki Markdown.
Zamiast kodu znaczników widać sformatowane nagłówki, tabele, łącza i obrazy.

![Wyrenderowany podgląd notatki obok źródła Markdown tej samej notatki](/screenshots/panels/note-preview.webp)

Skorzystaj z podglądu, aby sprawdzić, jak czyta się notatkę przed jej udostępnieniem, albo umieść go
w środku obszaru roboczego, aby czytać bez wyświetlania edytora. Aby zmienić źródło Markdown, użyj panelu
[Edytuj notatkę](note-edit.md).

## Podgląd notatki, do której prowadzi łącze

W edytorze lub podglądzie Markdown przytrzymaj **Ctrl** (**Cmd** w macOS) i
wskaż łącze do innej zindeksowanej notatki. Po chwili w wyskakującym okienku zobaczysz tytuł notatki
i sformatowany fragment. Ta funkcja jest domyślnie włączona. Aby ją wyłączyć, odznacz opcję **Pokaż podgląd łączy do notatek** w menu
**Ustawienia → Podgląd**.

Gdy łącza w stylu wiki są włączone, wskazanie `[[Project#Next steps]]` pokazuje
nagłówek **Next steps** i początek tej sekcji. Jeśli nagłówka nie uda się znaleźć,
fragment nie zostanie wyświetlony. Łącza zewnętrzne, załączniki i zaszyfrowane notatki
nie mają podglądu.

Zwolnij klawisz, odsuń wskaźnik od łącza, naciśnij **Esc** lub przejdź do innej notatki
bądź karty, aby zamknąć okienko. Podgląd nie otwiera karty ani nie wczytuje zdalnej zawartości.
Łącza nadal działają po kliknięciu w zwykły sposób.
