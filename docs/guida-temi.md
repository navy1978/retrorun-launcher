# Guida ai temi di RetroRunOS

Aggiornata il 21 novembre 2026. Si riferisce al launcher aggiornato, compreso
Black&White, e distingue il tema del launcher dal menu di RetroRun FE.

## 1. Dove si trovano i temi

Ogni tema è una cartella con un file `theme.xml`:

```text
mio-tema/
  theme.xml
  fonts/                 # facoltativa
  icons/                 # facoltativa
  systems/               # facoltativa
```

| Posizione | Uso |
| --- | --- |
| `resources/themes/ID/` nel repository launcher | Tema distribuito nel firmware |
| `/usr/share/retrorun-launcher/themes/ID/` sulla console | Copia di fabbrica, normalmente in sola lettura |
| `/storage/.config/retrorun-launcher/themes/ID/` sulla console | Tema personale modificabile e persistente |

La cartella personale prevale su quella di fabbrica con lo stesso ID.
Un ID usa lettere minuscole ASCII, numeri, trattino o underscore, massimo 64
caratteri: per esempio `black-white` o `mio-tema`. Il nome visualizzato può
contenere spazi. In XML scrivi `&amp;` per mostrare `&`.

Puoi trasferire i file con SFTP. I comandi seguenti si eseguono **sulla console
via SSH**. I percorsi del Mac sono diversi.

## 2. Modificare un tema esistente senza ricompilare

Esempio: personalizzare Black&White. Richiede un'immagine che lo includa; sulla
console attuale il suo manifest è già nella cartella personale.

```sh
mkdir -p /storage/.config/retrorun-launcher/themes/black-white
# Solo se non esiste già il file personale:
[ -f /storage/.config/retrorun-launcher/themes/black-white/theme.xml ] || \
  cp /usr/share/retrorun-launcher/themes/black-white/theme.xml \
     /storage/.config/retrorun-launcher/themes/black-white/theme.xml
```

Se il file personale esiste, fai una copia di backup prima di modificarlo.
Cambia i colori nel suo `theme.xml`. Per esempio `text="#FFFFFF"` rende bianco
il testo normale e `label="#AAAAAA"` rende grigie le informazioni secondarie.
Il testo selezionato viene scelto automaticamente per contrastare con la barra.

Apri **Tools → Settings → Appearance → Theme → Native theme** e seleziona il
tema, confermando l'applicazione. Le traduzioni possono cambiare le etichette.
Dopo modifiche a un tema già attivo, passa a un altro e torna al tuo: questo
ricarica manifest, font e cache delle immagini. In alternativa riavvia il
launcher quando non c'è un gioco attivo.

Per ripristinare la versione di fabbrica, sposta fuori da `themes/` la cartella
personale con lo stesso ID e riseleziona il tema. Le prove tramite bind di
binari fatte durante lo sviluppo restano temporanee fino al riavvio; i file
nella cartella personale, invece, persistono.

## 3. Creare un nuovo tema

Crea `/storage/.config/retrorun-launcher/themes/mio-tema/theme.xml`, oppure
`resources/themes/mio-tema/theme.xml` se vuoi distribuirlo con il progetto.
Puoi partire da un tema esistente e cambiare cartella, nome e colori.
Esempio completo di palette scura in grigio:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<theme version="1" name="Il mio tema">
  <colors background="#0B0B0B" text="#F2F2F2" label="#B0B0B0"
          heading="#FFFFFF" focus="#CCCCCC" active="#FFFFFF"
          disabled="#737373" panel="#171717" row="#202020"
          separator="#464646" selectedRow="#303030"
          overlay="#060606" track="#626262"/>
  <highContrast own="true"/>
  <artwork neon="#FFFFFF"/>
  <typography menu="20" secondary="17" heading="24" footer="14" log="16"/>
</theme>
```

Il launcher rileva le cartelle valide quando apre la scelta dei temi. Un tema
personale non richiede modifiche C++ per apparire nel launcher. Non devi copiare
le immagini standard: quelle mancanti vengono recuperate dal tema `default`.
I colori omessi usano i valori nativi, **non** quelli del tema che hai selezionato
prima. Per una palette interamente monocromatica definisci tutti i colori.

## 4. Significato dei colori

| Campo | Ruolo |
| --- | --- |
| `background` | Fondo generale |
| `text` | Testo principale |
| `label` | Informazioni secondarie e loghi non selezionati |
| `heading` | Titoli e accenti di attenzione |
| `focus` | Selezione di navigazione |
| `active` | Stato applicato, indicatori e conferme |
| `disabled` | Comandi non disponibili |
| `panel` | Pannelli e finestre |
| `row` | Fondo delle righe |
| `separator` | Bordi e separatori |
| `selectedRow` | Colore disponibile ai componenti che lo usano; la selezione condivisa principale deriva da `focus` |
| `overlay` | Fondo degli overlay |
| `track` | Tracce degli indicatori |

Usa `#RRGGBB`, oppure `#RRGGBBAA` dove il componente supporta l'alpha.
Non tutti i componenti trattano l'alpha nello stesso modo: non è un controllo
globale di opacità. Nell'implementazione attuale la selezione condivisa compone
`focus` al 78% sul fondo del tema; il testo selezionato è nero o bianco in base
al risultato. La scrollbar usa alpha 150/255 per il cursore e 100/255 per la
traccia. Questi valori sono condivisi nel codice, non proprietà XML.

`<highContrast own="true"/>` indica che il tema ha già una propria palette ad
alto contrasto, preservata dal relativo interruttore. Senza questo elemento,
High contrast cambia alcuni colori neutri mantenendo gli accenti. Controlla
quindi entrambe le impostazioni, soprattutto sui temi chiari o monocromatici.

## 5. Illustrazioni, loghi e immagini

`<artwork neon="#2680CE"/>` ricolora le linee rosse delle illustrazioni dedicate
`*/console.png`. Un valore neutro, per esempio `#FFFFFF`, converte queste
illustrazioni in grigio conservando trasparenza e luminosità delle linee.
Questo trattamento non modifica cover, screenshot, loghi o immagini arbitrarie.

Per sostituire un asset, usa lo stesso percorso relativo nel tuo tema:

```text
mio-tema/icons/systems/nes.png
mio-tema/systems/nes/console.png
```

Oppure aggiungi una mappatura esplicita:

```xml
<assets>
  <asset name="icons/systems/nes.png" path="loghi/nes.png"/>
  <asset name="systems/nes/console.png" path="disegni/nes.png"/>
</assets>
```

Inserisci `<assets>` dentro `<theme>`. Preferisci PNG con trasparenza e ritaglia
il margine vuoto superfluo. I percorsi sono relativi alla cartella del tema:
percorsi assoluti e `..` non sono ammessi. Gli ID degli asset devono coincidere
con quelli già usati dal progetto; copiare un nome nuovo non lo collega alla UI.
Rispetta licenze e attribuzioni di immagini e font.

## 6. Font e layout adattivo

Le dimensioni nel manifest sono valori di base, poi il launcher applica la
scala della risoluzione e l'impostazione **Font size: Normal/Bigger**. Conserva
la gerarchia fra titolo, menu, testo secondario e footer. Evita di aumentare
tutto per adattarti a un solo modello.

| Proprietà | Intervallo ammesso |
| --- | --- |
| `heading` | 18–36 |
| `menu` | 16–28 |
| `secondary` | 14–24 |
| `footer` | 12–20 |
| `log` | 12–24 |
| `layout padding` | 6–24 |
| `layout rowGap` | 0–10 |
| `layout rowScale` | 0,75–1,50 |
| `layout contentInset` | 0,025–0,20 |
| `layout gameTop` | 0,10–0,35 |

Esempio facoltativo:

```xml
<typography font="fonts/main.ttf" menu="20" secondary="17"
            heading="24" footer="14" log="16"/>
<layout padding="12" rowGap="3" rowScale="1" contentInset="0.08333333"/>
```

I decimali nell'XML usano il punto. Il font è facoltativo, massimo 4 MiB; se non
è caricabile viene usato quello di fallback. Sono disponibili anche le frazioni
`illustrationX` (0.35–0.75), `illustrationY` (0.10–0.35),
`illustrationWidth` (0.15–0.60) e `illustrationHeight` (0.20–0.70).
Lascia queste proprietà assenti per riutilizzare il layout standard, già
adattivo. Il launcher mantiene il clipping entro lo spazio disponibile.

## 7. Abbinare il tema di RetroRun FE

Il launcher legge XML; RetroRun FE usa palette compilate. Cambiare i colori XML
non cambia automaticamente i colori del menu FE. Con **Same as launcher** viene
trasmesso l'ID della palette FE abbinata, non l'intero manifest.

I temi inclusi hanno un abbinamento. Un nuovo ID personale non registrato usa
attualmente il fallback rosso in FE quando segue il launcher. Puoi scegliere
una palette FE indipendente in **Tools → Settings → System → RetroRun FE → Theme**.

Per distribuire anche una nuova palette FE servono queste modifiche:

1. In `src/video/osd-theme.h` del repository runtime, crea una palette con un
   ID stabile e registrala nel selettore. Parti da `blackWhite`/`launcherTheme`
   nelle sorgenti integrate di RetroRunOS. Riusa i ruoli semantici esistenti.
2. Nel launcher, aggiungi l'ID a `frontendThemeIds` e la corrispondenza in
   `frontendOsdTheme`, in `src/model/ThemeOptions.h`.
3. Ricompila FE e launcher. Aggiorna anche la libreria
   `libretrorun-frontend-backend.so.7` quando cambi l'API del backend: il launcher
   e la sua libreria devono provenire da sorgenti compatibili.
4. Aggiorna la revisione/patch runtime nella ricetta OS e l'export del launcher.
   Non applicare una patch già inclusa nella revisione runtime selezionata.
5. Verifica sia **Same as launcher** sia una scelta FE indipendente.

## 8. Salvare e distribuire nel progetto

Per modificare un tema di fabbrica lavora nel repository launcher, sotto
`resources/themes/ID/`, e committa manifest ed eventuali asset. Per un nuovo
tema solo launcher non serve una lista C++ aggiuntiva: la scansione è automatica.
Il registro C++ serve per l'abbinamento FE descritto sopra.

Dopo build e verifica del launcher, da una copia pulita del repository OS:

```sh
python3 tools/export-retrorun-components.py /percorso/al/repository/launcher
```

Il comando crea l'archivio delle sorgenti e aggiorna le otto ricette che lo
usano. Controlla e committa insieme archivio e ricette. Dal Mac, nella
configurazione di sviluppo corrente, il comando seguente importa il `main` OS
pubblicato, costruisce l'immagine nella VM, la verifica e la copia in Downloads:

```sh
bash "$HOME/Documents/build_retrorun.os"
```

Il helper usa sorgenti già pubblicate: un file non committato o un commit non
pushato non entrerà nell'immagine. Non scrive la scheda SD. L'installazione di
soli file nella cartella personale non richiede una nuova immagine.

## 9. Verifica prima di considerarlo finito

- Controlla Sistemi con loghi e con nomi testuali, lista giochi, Preferiti,
  Activity, Ports, impostazioni, finestre di conferma e scrollbar.
- Verifica testo normale, selezionato e disabilitato; stato applicato e focus
  devono restare distinguibili. Prova anche nomi lunghi e liste vuote.
- Prova almeno 480×320 e 640×480, poi le altre risoluzioni supportate; controlla
  Normal/Bigger e High contrast. Una preview non sostituisce la prova hardware.
- Controlla che immagini, testi e selezioni restino dentro il proprio spazio.
- Controlla il menu FE durante un gioco e l'indipendenza degli effetti video.
- Riavvia e verifica persistenza, tema selezionato e assenza di errori.

Un manifest non valido può essere rifiutato o causare il fallback all'avvio.
Controlla prima XML, ID, intervalli e percorsi. Il manifest deve restare entro
64 KiB e può contenere al massimo 256 mappature di asset. Non contiene CSS,
codice eseguibile o un interprete per i temi EmulationStation.
