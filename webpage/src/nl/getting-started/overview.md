# Overzicht

<ScreenshotCarousel />

<v-divider />

**Q** voor het [Qt framework](https://www.qt.io/) dat wordt gebruikt  
**Own** omdat je je eigen notities   
bezit **Notes** voor de notities die u maakt

<v-divider />

[QOwnNotes](https://www.qownnotes.org/) is het **open source** (GPL) platte tekstbestand **markdown notitie**-applicatie **voor GNU / Linux**, **MacOS** en **Windows**, die (optioneel) samenwerkt met de [**notitietoepassing**](https://github.com/nextcloud/notes) van [Nextcloud](https://nextcloud.com/) en [ownCloud](https://owncloud.org/) (opent nieuw venster).

::: tip
Sluit u aan bij onze [Telegram-groep](https://t.me/QOwnNotes) om ervaringen uit te wisselen, vragen te stellen en andere QOwnNotes-gebruikers te ontmoeten.
:::

[Begrijp het concept van QOwnNotes](concept.md)

## Kenmerken

- U kunt uw **bestaande tekst- of markdown-bestanden** gebruiken. U hoeft niets te importeren
- QOwnNotes is geschreven in C++ en geoptimaliseerd voor **laag verbruik van bronnen** (geen CPU en geheugenverslindende Electron-app)
- **Evernote en Joplin importeren**
- **Compatibel** met de [Notities](https://apps.nextcloud.com/apps/notes) applicatie van **Nextcloud / ownCloud** en **mobile** en Nextcloud Text
- Maak **[Nextcloud Deck](https://apps.nextcloud.com/apps/deck) kaarten aan** en koppel ernaar in je notities
- Ondersteuning voor **Delen van notities** op uw **OwnCloud** / **Nextcloud** server
- Beheer uw Nextcloud / ownCloud **todolijsten** (**Nextcloud-taken ** of **Tasks Plus** / **Calendar Plus**) of gebruik een andere **CalDAV-server** om uw taken te synchroniseren
- Verouderde **versies** van uw notities kunnen **hersteld** worden vanaf uw **Nextcloud / ownCloud **server
- **Notities in de prullenbak** kunnen vanaf uw **Nextcloud- of ownCloud**-server worden **hersteld**.
  - U kunt ook de **lokale prullenbak** of de **systeemprullenbak** gebruiken.
- **Externe wijzigingen** van notitiebestanden worden **bewaakt** (notities of notitielijsten worden opnieuw geladen)
- Ondersteuning voor **hiërarchische labeling van notities** en **notitie-submappen**
  - U kunt submappen verplaatsen en herschikken, waarbij links worden bijgewerkt, en kiezen welke submappen zichtbaar zijn.
- Optionele **notitielinks in wikistijl**, zoals `[[Note]]`, met automatisch aanvullen, kopankers, aliassen, teruglinks en ondersteuning voor herstructurering.
- [**Ingesloten notities**](markdown.md#note-embeds) zoals `![[Note]]` en `![[Note#Heading]]` tonen broninhoud in het Markdown-voorbeeld, ongeacht of links in wikistijl worden ondersteund. Plaats de insluiting op een aparte regel of kies een notitie of kop via **Invoegen → Notitie insluiten…**. Volg de bronlink om de ingesloten inhoud te bewerken.
- Optionele **versleuteling** van notities. AES-256 is ingebouwd, of u kunt aangepaste coderingsmethoden gebruiken zoals **[Keybase.io](https://keybase.io/)** ([encryption-keybase.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-keybase.qml)) of **PGP** ([encryption-pgp.qml](https://github.com/pbek/QOwnNotes/blob/main/docs/scripting/examples/encryption-pgp.qml))
- De **Notites-map** is **vrij te kiezen** (meerdere mappen met notities zijn ook mogelijk)
- **Het zoeken naar delen van woorden** in notities is mogelijk en zoekresultaten worden gemarkeerd in de notities
- [**Browser-extensie**](browser-extension.md) om **notities toe te voegen uit geselecteerde tekst**, **maak schermopnamen** of **beheer uw bladwijzers**
- [**Spellingcontrole**](../editor/spellchecking.md) en optionele ondersteuning voor [**LanguageTool**](../editor/languagetool.md), [**Harper**](../editor/harper.md) en [**Markdown LSP**](../editor/markdownlsp.md) (bijvoorbeeld [Marksman](https://github.com/artempyanykh/marksman) voor automatische aanvulling en diagnostiek of [Rumdl](https://github.com/rvben/rumdl) voor Markdown-controle).
- **Portable modus** om QOwnNotes mee te nemen op USB-sticks
- Ondersteuning voor **Scripting** en een online [**scriptrepository**](https://github.com/qownnotes/scripts) waar u scripts in de applicatie kunt installeren
- Ingebouwde **AI-ondersteuning** met scriptintegratie voor aanbieders als **OpenAI** en **Groq**.
  - Een ingebouwde **MCP-server** laat externe AI-agenten veilig notities zoeken en ophalen.
- **Vim-modus**
- **[Webapplicatie](web-app.md)** om **foto's van uw mobiele telefoon toe te voegen** in de huidige notitie in QOwnNotes op uw PC/laptop

## Uiterlijk

- **Markdown-markering** van notities en een **markdown-voorbeeldmodus**
  - Ondersteunt **afbeeldingsvoorbeelden in de tekst**, **secties inklappen op basis van Markdown-koppen** en het optioneel verbergen van Markdown-opmaaktekens.
- **Ondersteuning voor donkere thema’s** met direct omschakelen en aangepaste **kleurmodi** met een eigen **accentkleur**.
- Ondersteuning voor **Thema's** bij de **Markdown syntaxisaccentuering**
- U kunt [panelen](/panels/) herschikken, losmaken of stapelen om uw werkruimte in te delen.
- Ondersteuning voor **freedesktop-themapictogrammen**, u kunt QOwnNotes gebruiken met uw **native bureaubladpictogrammen** en met uw favoriete **donkere bureaubladthema**
- **Distraction free mode**, **Full-screen mode** en **Typewriter mode**
- **Regelnummers**
- **Blokselectie** en andere geavanceerde bewerkingsfuncties.
- Ondersteuning voor **globale sneltoetsen onder Wayland**.
- **Verschillen** tussen de huidige notitie en de extern gewijzigde versie worden in een dialoogvenster **weergegeven**.

## Talen

- **Beschikbaar in meer dan 60 verschillende talen** zoals Engels, Duits, Frans, Pools, Chinees, Japans, Russisch, Portugees, Hongaars, Nederlands en Spaans
  - [Uw hulp](../contributing/translation.md) wordt zeer op prijs gesteld om deze vertalingen te verbeteren of om QOwnNotes in meer talen te vertalen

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
