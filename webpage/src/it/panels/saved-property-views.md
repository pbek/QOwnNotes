# Viste delle proprietà salvate

Il pannello **Viste delle proprietà salvate** mostra tabelle riutilizzabili con le note della cartella attiva,
comprese quelle delle sottocartelle indicizzate. Puoi scegliere quali
[proprietà della nota](note-properties.md) mostrare come colonne, filtrare per valore
e impostare un ordinamento. Aprilo da **Finestra → Pannelli → Mostra il pannello Viste delle proprietà
salvate**. Per impostazione predefinita, il pannello si aggancia a sinistra, a meno che la disposizione salvata non lo collochi
altrove.

![Pannello Viste delle proprietà salvate con tre bozze ordinate per priorità, stato e date di revisione](/screenshots/panels/saved-property-views.webp)

Per creare la vista **Draft notes** qui sopra, aggiungi prima le proprietà `status`, `priority`
e `review-date` ad alcune note con il pannello Proprietà della nota.
Usa `draft` per lo stato delle note da includere e valori numerici per la priorità,
in modo che la vista le ordini numericamente.

1. Fai clic su **Nuovo** e inserisci `Draft notes` come nome.
2. Seleziona le colonne `status`, `priority` e `review-date`. Trascina le colonne per cambiarne l’ordine.
3. Ordina per `priority` e lascia **Decrescente** non selezionato.
4. Fai clic su **Aggiungi filtro** e imposta per `status` **Uguale a**, **Testo**, `draft`.
5. Fai clic su **Salva**.

Usa l’elenco a discesa per passare da una vista all’altra. Fai doppio clic su una riga oppure selezionala e premi
**Invio** per aprire la nota. **Modifica** cambia la vista selezionata; **Elimina** rimuove
la vista senza cancellare alcuna nota.

Per cambiare un valore senza aprire la nota, seleziona la cella della proprietà e premi
**F2**. In alternativa fai clic su **Modifica proprietà** o scegli **Modifica proprietà** dal menu contestuale
della cella. Puoi modificare valori già esistenti di tipo testo, numero, booleano, data ed elenco. Negli elenchi puoi aggiungere, modificare, rimuovere o riordinare
le singole voci. Usa il
[pannello Proprietà della nota](note-properties.md) per aggiungere una proprietà mancante,
rinominare una proprietà o cambiarne il tipo.

Il salvataggio modifica l’intestazione YAML della nota, lasciando invariata la definizione della vista. La riga potrebbe spostarsi o scomparire
se il nuovo valore cambia la sua posizione nell’ordinamento oppure non soddisfa più
i filtri. Annullando, la nota rimane invariata. Dalla vista non si possono modificare né le note di sola lettura né quelle con modifiche
non salvate.

Tutti i filtri devono essere soddisfatti. L’uguaglianza del testo distingue tra maiuscole e minuscole; **Contiene** non fa tale
distinzione. I numeri e le date vengono confrontati per valore; i valori mancanti vengono ordinati per ultimi.
Le note cifrate sono escluse e le intestazioni non supportate non corrispondono
ai filtri per proprietà.

Le definizioni delle viste si trovano in `notes.sqlite` nella cartella delle note,
non nelle note stesse. Se sincronizzi quel database e due copie hanno versioni diverse di una vista, QOwnNotes
mantiene la copia in conflitto del database invece di scegliere una versione. Aggiorna tutte le installazioni desktop di QOwnNotes che sincronizzano la cartella
prima di fare affidamento su questa protezione.
Le versioni precedenti uniscono solo le etichette.
