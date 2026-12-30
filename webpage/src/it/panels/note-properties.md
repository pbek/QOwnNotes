# Proprietà della nota

Il pannello **Proprietà della nota** legge e modifica i metadati semplici nell’intestazione YAML
all’inizio della nota corrente. Usa la tabella per aggiungere, modificare o rimuovere metadati come lo stato di una bozza,
la data di revisione o un elenco di argomenti.

![Pannello Proprietà della nota con valori di tipo testo, numero, booleano, data ed elenco](/screenshots/panels/note-properties.webp)

Quando aggiungi o rinomini una proprietà, digita un nuovo **Nome**. Per usare un nome già presente nella cartella delle note attiva,
inizia a digitarlo per completarlo automaticamente oppure sceglilo dall’elenco a discesa.

Per inserire una voce in una proprietà di tipo **Elenco**, usa **Aggiungi elemento**. Seleziona una voce per modificarne il tipo o il valore,
rimuoverla o spostarla verso l’alto o verso il basso. Le voci di testo possono contenere virgole e virgolette
senza bisogno di caratteri di escape YAML.

A differenza delle [etichette nota](note-tags.md), queste proprietà vengono memorizzate nel file
Markdown stesso. Il pannello non consente di modificare note cifrate o strutture YAML
non supportate. Consulta [Intestazione YAML](../getting-started/markdown.md#frontmatter)
per i tipi e la sintassi supportati.
