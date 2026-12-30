# Installatie op macOS™

Download de nieuwste **macOS disk image** van [QOwnNotes Releases on GitHub](https://github.com/pbek/QOwnNotes/releases), open deze en sleep de **QOwnNotes** -app naar je **application folder**.

Om te beginnen moet je met de rechtermuisknop op de applicatie klikken en op **Open** klikken om QOwnNotes te openen.

De GitHub-uitgave `QOwnNotes.dmg` is een **universeel uitvoerbaar bestand** dat met **Qt6** is gebouwd. Voor het universele uitvoerbare bestand is minimaal macOS 13 (Ventura) vereist.

De oudere Qt5-versie is beschikbaar als `QOwnNotesQt5.dmg`. In deze versie kunt u de ingebouwde updater niet gebruiken, dus moet u nieuwe versies handmatig downloaden.

::: waarschuwing Bij de foutmelding `QOwnNotes.app niet kan worden geopend omdat de ontwikkelaar niet kan worden geverifieerd` kunt u de macOS **Beveiligingsinstellingen** openen en `Toch openen` selecteren.

Om de applicatie uit de quarantaine te halen, kunt u ook de volgende opdrachtregel uitvoeren:

```bash
xattr -r -d com.apple.quarantine /Applications/QOwnNotes.app
```

:::

::: tip
De applicatie gebruikt een **interne updater** om zichzelf bij te werken. Rechtsonder in de applicatie wordt de nieuwste versie getoond.
:::

## Homebrew

Homebrew heeft zijn [officiële QOwnNotes-cask](https://formulae.brew.sh/cask/qownnotes) op 1 september 2026 uitgeschakeld omdat die niet door de Gatekeeper-controles kwam. Gebruik voor een directe installatie de hierboven genoemde schijfkopie van GitHub.

De [externe Open Tap-repository](https://github.com/open-tap/homebrew-casks) biedt een cask die de schijfkopie van GitHub downloadt en tijdens de installatie de macOS-quarantainemarkering verwijdert:

```bash
brew install --cask open-tap/casks/qownnotes
```

## Nix

Je kunt QOwnNotes ook installeren met de [Nix pakketbeheerder](https://wiki.nixos.org/wiki/Nix_package_manager) onder macOS op **x86 en Apple Silicon**, zie [Installatie via Nix](./nix.md).

::: tip
Gebruik bij voorkeur het NixOS Unstable-kanaal om de nieuwste versie van QOwnNotes te krijgen.
:::
