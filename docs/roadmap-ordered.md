# Scaletta ordinata — 25 ottobre 2026

Ordine consigliato delle attività ancora aperte. Le specifiche sono registrate,
non avviate automaticamente. La checklist principale conserva i dettagli e le
evidenze delle parti già completate. Nuove funzioni opzionali non devono bloccare
indefinitamente la stabilizzazione della versione 1.

1. **Chiudere core alternativi e compatibilità salvataggi.** Attivare e verificare
   il candidato canonico Flycast 2022 LE aggiornato: sorgente pubblicato e build
   preparata non equivalgono ad attivazione sulla console. Verificare Dreamcast,
   Naomi, Atomiswave e Saturn, core originale dei vecchi stati, SRAM/VMU separate,
   opzioni globali/sistema/ROM e persistenza. Il ripristino originale non deve
   sovrascrivere stati incompatibili. Valutare separatamente nel runtime il
   supporto libretro audio-buffer necessario al vero frameskip Auto di Yabadabadoo;
   attualmente il core può ripiegare su intervallo fisso.
2. **Consolidare i confini Launcher/OS e i pacchetti.** Portare gli ultimi export
   e pin di Launcher/runtime ai sorgenti approvati, integrare MuPDF e tutti gli
   override accettati nell'immagine. Completare progressivamente i confini rimasti
   su persistenza impostazioni/storage/libreria/activity, senza una riscrittura.
   La GUI non deve assumere nuove responsabilità di rete o installazione.
3. **Nuova immagine completa e SD da zero.** Build riproducibile, provenienza,
   licenze, checksum e verifica offline; poi test installazione, provisioning,
   Wi-Fi/SSH/SFTP e partizione GAMES senza overlay di sviluppo. Verificare
   conservazione dati, reboot e recupero da configurazione/avvio interrotto.
4. **Regressione e misure reali RG351MP.** ROM ZIP/dischi/sottocartelle, scraping,
   BIOS, core alternativi, stati/screenshot, RetroAchievements, manuali locali,
   audio, notifiche/rumble, standby/risveglio e spegnimento. Verificare GAMES da
   macOS/Windows/Linux, avvisi batteria 20/10/5%, boot/launch/return, RAM/CPU/FPS e
   autonomia; ottimizzare solo problemi misurati. Quindi candidata 1.0 RC.
5. **Manuali online: chiusura servizio ScreenScraper.** Il viewer e il percorso
   locale esistono già. Restano credenziali sviluppatore per build ufficiali,
   conferma delle condizioni di accesso senza account utente obbligatorio,
   risposte reali/limiti/errori/lingue e copertura PDF. Nessun segreto nei repo.
   Non bloccare il funzionamento offline o fingere un servizio online operativo.
6. **Preparazione 1.0.** Pulizia mirata dei componenti/branding AmberELEC inutili,
   documentazione coerente, licenze e attribuzioni conservate, procedure di
   aggiornamento/backup/recupero e QA finale. Eventuale nuova storia Git è una
   decisione separata, con backup e provenienza: nessuna riscrittura automatica.
   Pulizia di build/export locali solo dopo inventario e conservazione degli
   artefatti utili; non eliminare dati utente per liberare spazio.
7. **Seconda SD.** Prima studiare e riusare il meccanismo AmberELEC; poi storage
   giochi selezionabile, percorsi ROM/BIOS/salvataggi e assenza/errore/rimozione
   della scheda. Nessuna formattazione automatica. Backend OS, non logica GUI.
8. **Backup remoto con rclone.** Estendere il backup locale già accettato usando
   remoti esistenti, progress/cancel, validazione restore e dati dei diversi core
   correttamente separati. Nessuna configurazione email aggiuntiva. Sincronizzazione
   salvataggi opzionale solo dopo una politica chiara per conflitti/compatibilità.
9. **Script importabili.** Runner generico POSIX-shell implementato come candidato;
   runner provato e accettato sulla console; resta il protocollo interattivo per le utilità successive. Separatamente i bundle BIOS e manuali: esclusi da TUTTI i repo,
   push, export e immagini OS, consegnati solo esternamente per importazione.
10. **Lingue.** Spagnolo, francese, olandese, tedesco e portoghese; inglese rimane
    default/fallback. Completare traduzioni dei diagnostici e QA popup/testi
    scorrevoli a 640x480, oltre a italiano e inglese già disponibili.
11. **Internet Archive Browser generico.** Navigazione accettata; correzione GAMES/download e visualizzatore
    immagini installati, da verificare. Tools -> Internet Archive; query
    manuali inalterate, API JSON paginata, dettagli/file, download singolo
    confermato e annullabile in directory generica, avviso persistente e percorsi
    sicuri. Nessuna ricerca/catalogo/logica ROM/BIOS/giochi e nessuna estrazione o
    installazione. Vedi [specifica](internet-archive-browser.md).
12. **Media V1 con mpv.** Candidato implementato e installato: importazione `.url`
    da GAMES/media, playlist locali/HTTP(S) con cache/refresh, gruppi/liste leggere,
    IPC e ritorno alla stessa voce. Prova reale DRM e decodifica HLS completate;
    restano QA fisica dei comandi, playlist dell’utente, prestazioni e audit del
    vecchio stack mpv/FFmpeg prima della release. Decodifica software, niente V2.
    Vedi [stato e limiti](media-v1.md).
13. **Migliorie successive del prodotto.** Feed pubblico verificato per gli
    aggiornamenti core, Save & Shutdown/Instant Play, ulteriori preferenze di
    scraping/regione e titoli disco, limite RetroAchievements sui giochi storici
    senza trofei, confronto misurato con 351Files. Copia/spostamento ricorsivo di
    cartelle e modifica testi restano estensioni eventuali, non già implementate.
14. **Temi ES completi e altri dispositivi.** Compatibilità completa distinta
    dall'adapter Art Book Water già presente; poi immagini hardware separate e
    confronto kernel legacy/mainline soltanto dopo stabilità RG351MP.

Non assegnate alla V1 Media: EPG/XMLTV, immagini, preferiti/history/resume media,
overlay avanzato, tracce audio/sottotitoli, cambio canale durante playback e libmpv.
Nessuna nuova release, riscrittura Git, pulizia distruttiva o pubblicazione viene
autorizzata implicitamente da questa scaletta.
