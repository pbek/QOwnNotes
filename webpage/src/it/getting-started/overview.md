# Panoramica

<ScreenshotCarousel />

<v-divider />

**Q** per il [framework Qt](https://www.qt.io/) usato  
**Own** perché possiedi le tue note  
**Notes** per le note che prendi

<v-divider />

[QOwnNotes](https://www.qownnotes.org/) è l'applicazione **open source** (GPL) file di testo semplice per **prendere note in markdown** per **GNU / Linux**, **macOS** e **Windows**, che (opzionalmente) funziona insieme all '[**applicazione note**](https://github.com/nextcloud/notes) di [Nextcloud](https://nextcloud.com/) e [ownCloud](https://owncloud.org/).

::: tip
Unisciti al nostro [gruppo Telegram](https://t.me/QOwnNotes) per discutere, imparare e conoscere la comunità di QOwnNotes.
:::

[Comprendere il concetto di QOwnNotes](concept.md)

## Caratteristiche

- Puoi usare i tuoi **pre-esistenti documenti di testo o markdown** senza la necessità di importarli
- QOwnNotes è scritto in C++ ed è ottimizzato a basso **consumo di risorse** (nessuna CPU e app Electron affamata di memoria)
- **Importa Evernote e Joplin**
- **Compatibilità** con l'applicazione [Notes](https://apps.nextcloud.com/apps/notes) di **Nextcloud / Owncloud**, la versione mobile** e Nextcloud Text</p></li>
- Crea un **[Nextcloud Deck](https://apps.nextcloud.com/apps/deck) cards** e collegalo alle tue note
- Supporto per la **condivisione delle note** sul tuo server **ownCLoud** / **Nextcloud**
- Gestisci la tua **lista delle cose da fare** di Nextcloud / OwnCloud (**Nextcloud tasks** o **Tasks Plus** / **Calendar Plus**) o usa un altro **server CalDAV** per sincronizzare i tuoi incarichi
- Le **note cancellate** possono essere **ripristinate** dal tuo server **Nextcloud / ownCloud**
- Le **note nel cestino** possono essere **ripristinate** dal tuo server **Nextcloud / ownCloud**.
  - Puoi usare anche il **cestino locale** o il **cestino di sistema**.
- Le ** modifiche esterne** ai files delle note vengono **prese in considerazione** (le note o l'elenco di esse vengono aggiornati)
- Supporto per la **gerarchia dell'etichettatura alle note** e alle **sottocartelle delle note**
  - Puoi spostare e riorganizzare le sottocartelle aggiornando i collegamenti e scegliere quali sottocartelle mostrare.
- **Collegamenti alle note in stile wiki** facoltativi, come `[[Note]]`, con completamento automatico, ancore per le intestazioni, alias, collegamenti in entrata e supporto al refactoring.
- Gli [**incorporamenti di note**](markdown.md#note-embeds) come `![[Note]]` e `![[Note#Heading]]` mostrano il contenuto originale nell’anteprima Markdown, indipendentemente dal supporto dei collegamenti in stile wiki. Inserisci il riferimento su una riga a sé stante oppure usa **Inserisci → Incorpora nota…** per scegliere una nota o un’intestazione. Segui il collegamento alla fonte per modificare il contenuto incorporato.
- **Cifratura** opzionale delle note. Sistema AES-256 preinstallato, altrimenti puoi usare il tuo metodo di cifratura come **[Keybase.io](https://keybase.io/)** ([encryption-keybase.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-keybase.qml)) o **PGP** ([encryption-pgp.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-pgp.qml))
- La **cartella delle note** può essere **scelta liberamente** (è possibile scegliere più cartelle delle note)
- **La ricerca di parole parziali** nelle note è possibile e i risultati di essa sono evidenziati nelle note
- [**Estensione browser**](browser-extension.md) per **inserire note da testo selezionato**, **fare catture di schermata** o **gestire i tuoi segnalibri**
- [**Controllo ortografico**](../editor/spellchecking.md) e supporto facoltativo per [**LanguageTool**](../editor/languagetool.md), [**Harper**](../editor/harper.md) e [**Markdown LSP**](../editor/markdownlsp.md) (ad esempio [Marksman](https://github.com/artempyanykh/marksman) per completamento e diagnostica o [Rumdl](https://github.com/rvben/rumdl) per controllare il Markdown).
- **Modalità portatile** per portare QOwnNotes con te su una chiavetta USB
- **Supporto allo scripting** e un [**repository di script**](https://github.com/qownnotes/scripts) online da cui puoi installare script nella tua applicazione
- **Supporto per l’IA** integrato, con integrazione tramite script per servizi come **OpenAI** e **Groq**.
  - Il **server MCP** integrato consente agli agenti IA esterni di cercare e recuperare le note in modo sicuro.
- **Modalità Vim**
- **[Applicazione web](web-app.md)** per **inserire foto dal tuo telefono cellulare** nella nota corrente di QOwnNotes sul tuo desktop</ul>

## Aspetto

- **Evidenziazione del markdown** delle note e **modalità di anteprima del markdown**
  - Include **anteprime delle immagini nel testo**, **compressione delle sezioni per intestazione Markdown** e la possibilità di nascondere la sintassi di formattazione Markdown.
- Supporto per il **tema scuro** con passaggio immediato e **modalità colore** personalizzate con un proprio **colore di risalto**.
- **Supporto dei temi** per l'**evidenziazione della sintassi di Markdown**
- Puoi riordinare, sganciare o impilare i [pannelli](/panels/) per adattarli alla tua area di lavoro.
- Supporto per **icone del tema freedesktop**, puoi usare QOwnNotes con le tue **icone desktop native** e con il tuo **tema desktop scuro** preferito
- **Modalità senza distrazioni**, **Modalità a schermo intero** e **Modalità macchina da scrivere**
- **Numeri di riga**
- **Selezione a blocchi** e altre funzioni avanzate di modifica.
- Supporto per le **scorciatoie da tastiera globali in Wayland**.
- Le **differenze** tra la nota corrente e la versione modificata esternamente vengono **mostrate** in una finestra di dialogo.

## Lingue

- **Disponibile in più di 60 lingue diverse** come inglese, tedesco, francese, polacco, cinese, giapponese, russo, portoghese, ungherese, olandese e spagnolo
  - [Il tuo aiuto](../contributing/translation.md) è molto apprezzato per migliorare queste traduzioni o per tradurre QOwnNotes in più lingue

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
