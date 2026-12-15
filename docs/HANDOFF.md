# SneakyPen: stato del software e problemi aperti (aggiornato al 15/12/2026, firmware v0.6.0)

Documento di passaggio per lavorarci con Claude Code. Riassume cosa c'è, come si compila e cosa non funziona ancora.

## Cos'è la penna

Penna AI per studenti (anche DSA). Si scrive una domanda oppure si fotografa il foglio, e la risposta arriva sul display.

- MCU: ESP32-S3FH4R2 (4 MB flash QIO, 2 MB PSRAM quad), quarzo 40 MHz, USB-C nativa (sul PC di Federico è COM7).
- Display: OLED 0,91" SSD1306 128x32 su I2C 0x3C (SDA 5, SCL 6).
- IMU: LSM6DSO su I2C 0x6A, INT1 su GPIO4. WHO_AM_I 0x0F = 0x6C.
- Un solo tasto su GPIO1 (premuto = LOW, va bene per il risveglio dal deep sleep).
- Batteria su GPIO2 (partitore 1M/1M, x2), USB presente su GPIO7 (partitore 100k/150k).
- Camera OV2640 (alimentazione con GPIO21 LOW): funziona dal 15/12 con un adattatore che rigira il flat. Vedi "Problema 3".
- Antenna chip Walsin RFANT3216120A5T con rete di accordo R16/C19 (montati: R16 = 0 Ω, C19 non montato). Vedi "Problema 1".
- Mappa completa dei pin in `firmware/SneakyPen/sneakypen_pins.h` e in `docs/hardware.md`.

## Cosa c'è in questo repo

| Cartella | Cosa |
|---|---|
| `index.html` | Pagina note (GitHub Pages: https://federicofassio.it/sneakypen-notes/) |
| `firmware/SneakyPen/` | Firmware v0.6.0 (sketch Arduino: `SneakyPen.ino` vuoto + `SneakyPen_main.cpp`) |
| `worker/` | Worker Cloudflare `sneakypen-ai` (Gemini + note dalla pagina web) |
| `docs/` | Questo documento e le note hardware |

Il vecchio firmware "passo 1" (U8g2 a moduli, con simulatore) sta nel repo privato `DoubleF35/sneakypen`. Grafica, icone e animazione degli occhi della v0.3 vengono da lì.

## Caricare un binario già pronto (senza compilare)

- `SneakyPen.ino.bin` all'indirizzo **0x10000**: aggiorna solo il programma, **tiene note, reti Wi-Fi e taratura**.
- `SneakyPen.ino.merged.bin` all'indirizzo **0x0**: immagine completa da 4 MB, **cancella note, reti e taratura**.
- Con esptool: `esptool --chip esp32s3 -p COM7 write-flash 0x10000 SneakyPen.ino.bin`. Dal browser: https://espressif.github.io/esptool-js/ (Connect, poi file e indirizzo).

## Compilare e caricare il firmware

1. Copia `firmware/SneakyPen/secrets.h.example` in `firmware/SneakyPen/secrets.h` e metti i valori veri. Sul PC di Federico il file giusto c'è già in `Downloads\SneakyPen_S3\software\SneakyPen\secrets.h`.
2. Core esp32 3.3.7, libreria U8g2.
3. Con arduino-cli (quello dell'Arduino IDE sta in `C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`):

```
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashMode=qio,FlashSize=4M,PSRAM=enabled,PartitionScheme=huge_app --output-dir firmware/SneakyPen/build firmware/SneakyPen
arduino-cli upload  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashMode=qio,FlashSize=4M,PSRAM=enabled,PartitionScheme=huge_app -p COM7 --input-dir firmware/SneakyPen/build firmware/SneakyPen
```

- La compilazione richiede 2-4 minuti. `firmware/SneakyPen/build` è già in `.gitignore`.
- Finché non c'è la batteria `AUTO_SLEEP` è 0 (`config.h`): la penna non va in deep sleep da sola, solo dal menu Spegni o col comando `z`. Se l'upload dice che COM7 non esiste, è in deep sleep: premi il tasto.
- Il codice sta in un `.cpp` e non nell'`.ino` perché i prototipi generati in automatico dall'IDE rompevano i tipi (AxisNav, Ev, Net).

## Versioni

- **v0.4** (10/12): camera, voce di menu Foto e domanda. Era partita dalla v0.3 e non aveva le correzioni sotto.
- **v0.3.2-0.3.5** (03/12): Wi-Fi a 5 dBm (vedi "Problema 1"), note sincronizzate col cavo, tastiera con passo ripetuto, comandi di diagnosi.
- **v0.4.1** (10/12): le due cose insieme, più il comando seriale `FOTO` per provare foto e Gemini dal cavo.
- **v0.4.2** (15/12): la voce di menu diventa **Foto a Gemini**: niente domanda da scrivere, si scatta e Gemini risponde a quello che vede (il worker, con `X-Question` vuoto, spiega o risolve quello che c'è nel foglio). La rete Wi-Fi di fabbrica si salva solo se `DEFAULT_WIFI_SSID` non è vuoto, così si può dare un binario senza la propria rete. Comandi diagnostici `CAM pin`, `CAM on/off`, `CAM xclk= t=`.
- **v0.5.0** (15/12): ci si muove solo col tasto, l'inclinazione non serve più. Clic = avanti (menu, liste e tastiera; dall'ultima voce si torna alla prima), doppio clic entro 300 ms (`BTN_DOUBLE_MS`) = OK, pressione lunga = indietro. Il clic singolo arriva 300 ms dopo il rilascio (si aspetta un eventuale secondo clic). Nella tastiera il clic va al tasto dopo e a fine riga va a capo; il doppio clic scrive il tasto. Tolta la taratura (all'avvio e in Impostazioni). Provata a mano da Federico il 15/12: funziona e il doppio clic va bene, ma per scrivere col solo tasto è troppo lento.
- **v0.5.1** (15/12): nella tastiera torna l'inclinazione (come fino alla 0.4.2): ci si muove inclinando, clic = scrive il tasto (subito, senza aspettare il doppio clic), lungo = indietro. Torna la taratura (al primo avvio e in Impostazioni). Menu e liste restano col tasto. Caricata sulla penna (HELLO 0.5.1, taratura salvata ancora presente, nessun brownout); la tastiera non è ancora stata provata a mano.
- **v0.6.0** (15/12): formule disegnate sul display. Le richieste a Gemini (testo e foto) mandano `X-Math: 1`; il worker allora chiede i passaggi e mette ogni formula da sola su una riga `$$...$$` in LaTeX. Il lettore di testo disegna queste righe con un piccolo motore LaTeX in `SneakyPen_main.cpp` (`TexParser`, `mLayout`, `mDraw`): `\frac`, `\sqrt` (anche `[n]`), `^`, `_`, parentesi tonde e `\left`/`\right` che crescono col contenuto, `\boxed`, `\text`, funzioni (`\sin`, `\log`...), lettere greche e simboli (≤ ≥ ≠ ≈ ∞ → ⇒ ± · × ÷ ∫ ∂ °) disegnati a pixel. Font 5x7, esponenti e frazioni dentro frazioni 4x6. Una formula più larga del display scorre da sola avanti e indietro. Le primitive di disegno sono tagliate a mano (`mLine`, `mHLine`...): quelle di u8g2 hanno coordinate a 8 bit e con valori negativi le linee oblique facevano il giro. Nuovo comando seriale `TEX`. Provato sulla penna: `TEX` con formula quadratica, frazioni annidate, `\boxed`, integrale, radice cubica; worker con `X-Math` provato dal PC (passaggi con formule per la matematica, solo testo per le altre domande). **Non ancora provato a mano**: una domanda di matematica dal menu della penna (la penna era scollegata dal PC quando il worker era pronto).

## Novità della v0.4: camera

- Voce di menu **Foto e domanda**: scrivi la domanda (facoltativa: OK a vuoto = "spiega quello che c'è nel foglio"), si apre il mirino, tasto = scatta, pressione lunga = indietro.
- **Mirino:** OV2640 in scala di grigi QQVGA (160x120, 2 buffer, grab latest), disegnato in 43x32 px a sinistra del display con retino Bayer 4x4 e livelli automatici.
- **Scatto:** la camera viene riavviata in JPEG `CAM_FRAME` (UXGA 1600x1200) qualità `CAM_JPEG_Q` (10). Scarta `CAM_SKIP_FRAMES` fotogrammi per l'esposizione, aspetta che la penna sia ferma (IMU, max 1,2 s), copia il JPEG in PSRAM e **spegne la camera prima di accendere il Wi-Fi**, così non tirano corrente insieme.
- **Invio:** POST `image/jpeg` al worker `/ask`, domanda nell'header `X-Question` (URL-encoded), timeout 60 s.
- **Accensione/spegnimento:** GPIO21 LOW, 50 ms, `esp_camera_init` con SCCB sulla porta I2C 1 (la 0 è di display e IMU). Allo spegnimento `esp_camera_deinit` e **tutti i pin della camera in ingresso**, altrimenti la camera si alimenta dai pin.
- Impostazioni in `config.h`: `CAM_FRAME`, `CAM_JPEG_Q`, `CAM_XCLK_HZ`, `CAM_SKIP_FRAMES`, `CAM_VFLIP`, `CAM_HMIRROR`.
- Comandi seriali nuovi: `CAM` (accende la camera e stampa il PID, l'OV2640 è 0x26) e `SNAP` (scatta e manda il JPEG in base64: `JPEG <byte>`, righe da 76 caratteri, `END`). Servono a provare camera, messa a fuoco e inquadratura anche senza Wi-Fi.
- Compilata il 10/12 con arduino-cli 1.4.1 e core esp32 3.3.7: 1.230.251 byte (39%), RAM globale 60 KB.
- **Prove del 10/12 (v0.4.1 sulla penna, camera collegata):** il sensore non risponde, quindi mirino, `SNAP` e `FOTO` non si sono ancora potuti provare. Il worker invece accetta le foto: un foglio finto (JPEG 1600x1200, 39 KB) mandato dal PC come lo manda la penna riceve la risposta giusta di Gemini in 1,3-1,5 s. Dettagli in "Problema 3".

## Cosa fa il firmware (dalla v0.3)

- **Grafica (U8g2):** all'avvio occhi furtivi, poi la penna scrive "SneakyPen". Menu a carosello con icone 16x16. Barra di stato con batteria, USB e Wi-Fi. Durante le attese gli occhi si guardano intorno (task FreeRTOS separato), allo spegnimento si chiudono.
- **Comandi:** tasto breve = scegli, tasto lungo (600 ms) = indietro. La barra sotto il titolo si riempie mentre tieni premuto.
- **Fino alla 0.4.2 valeva per tutto; dalla 0.5.1 l'inclinazione si usa solo nella tastiera (menu e liste col tasto):**
- **Movimento a scatti:** un'inclinazione oltre ~15° (0,25 g rispetto alla posizione di partenza, tenuta 120 ms) fa un passo. Per il passo dopo bisogna tornare dritti. Il riferimento segue piano la mano quando la penna è quasi dritta. Parametri in `config.h`: `NAV_DEAD`, `NAV_FAR` e `NAV_REPEAT_MS` (solo tastiera, vedi sotto), `NAV_HOLD_MS`, `IMU_ALPHA`.
- **Taratura:** al primo avvio, in 3 passi (posizione di lettura, inclina a destra, inclina in giù). Si salva in NVS e si rifà da Impostazioni.
- **Menu:** Chiedi a Gemini, Foto a Gemini, Note, Wi-Fi, Impostazioni, Info, Spegni.
- **Tastiera:** 3 righe x 16 tasti da 8x8 px nella parte bassa. Pagine minuscole, maiuscole e simboli con le accentate; tasti spazio, cancella e OK.
  - In orizzontale un'inclinazione piccola sposta di un tasto.
  - Tenendo un'inclinazione forte, oltre ~33° (`NAV_FAR`, 0,55 g), dopo il primo passo il cursore avanza di un tasto ogni 0,5 s (`NAV_REPEAT_MS`). In fondo alla riga si ferma; tornando dritti si ferma dov'è.
  - Il passo singolo invece fa il giro: dall'ultimo tasto della riga si passa al primo.
  - I menu restano a un passo per inclinazione.
- **Wi-Fi:** fino a 4 reti in NVS. Al primo avvio salva `DEFAULT_WIFI_SSID` da `secrets.h`. Il Wi-Fi si accende solo quando serve. Potenza di trasmissione fissa a 5 dBm (`WIFI_TX_QDBM` in `config.h`), reimpostata a ogni accensione: sopra ~8 dBm questa scheda non si connette (vedi "Problema 1").
- **Gemini:** POST text/plain al worker `/ask` con l'header `X-Pen-Token`. La risposta si scorre e non viene salvata.
- **Note:** su LittleFS (`/notes.txt`, una per riga, al massimo 50). Il menu Note ha Nuova nota, Scarica dal web e l'elenco (leggi, modifica, elimina).
  - Se le note cambiano dal cavo (`ADD`/`SET`/`DEL`) mentre la lista è aperta, la lista sulla penna si ridisegna da sola. Sulla seriale compare "note cambiate dal cavo: aggiorno la lista".
  - Nuova nota e Scarica dal web ricaricano le note prima di salvare, così non sovrascrivono quelle arrivate dal cavo.
  - Modifica ed Elimina ritrovano la nota giusta anche se nel frattempo ne sono arrivate altre.
- **Deep sleep:** dal menu Spegni o col comando `z`. Con `AUTO_SLEEP 1` anche dopo 3 minuti senza usarla e con batteria sotto 3,3 V; ora è 0 perché la batteria non c'è ancora. Si risveglia col tasto.

### Comandi seriali (115200, una riga per comando)

| Comando | Risposta |
|---|---|
| `HELLO` | `SNEAKYPEN 0.6.0` |
| `NOTES` | `NOTE <i> <testo>` per ogni nota, poi `END` |
| `ADD <testo>` / `SET <i> <testo>` / `DEL <i>` | `OK` o `ERR ...` |
| `CAM [xclk=10] [t=500]` | accende la camera, stampa `camera ok, PID 0x26` e la rispegne. Se non la trova fa la diagnosi: livelli di SIOD/SIOC a camera spenta e accesa, attività di VSYNC/HREF/PCLK/D7, scansione del bus SCCB e registri di identificazione di chi risponde. `xclk` (MHz) e `t` (ms dopo l'accensione) valgono solo per la diagnosi. Finisce con `END` |
| `CAM on` / `CAM off` | tiene la camera accesa con XCLK, per misurare col tester CAM_3V3, 2,8 V (U6) e 1,2 V (U7); `CAM off` la spegne. Mai con il modulo del 10/12 inserito (vedi "Problema 3") |
| `CAM pin` | il flat tocca? Legge ogni pin della camera col pull-up e col pull-down, a camera spenta e accesa: `-` = nessuno tiene il pin, `0`/`1` = tenuto basso/alto. Va confrontato con il flat tolto. Finisce con `END` |
| `SNAP` | scatta in UXGA e stampa `JPEG <byte>`, il JPEG in base64 a righe, `END` |
| `TEX testo;;$$formula$$` | disegna testo e formule come il lettore (`;;` = a capo) e stampa i pixel del display come `#` e `.`, una pagina da 32 righe alla volta. Serve a provare le formule senza Gemini |
| `FOTO [domanda]` | come Foto a Gemini ma senza mirino (dal cavo si può aggiungere una domanda): scatta, si connette, manda la foto al worker e stampa byte, tempi, codice HTTP e la risposta di Gemini, poi `END`. Senza domanda Gemini spiega quello che vede |
| `NET` oppure `NET p=7 n=5` | prova completa come la usa la penna: si connette alle reti salvate (potenza di `config.h`, oppure `p=` in dBm solo per la prova) e fa GET HTTPS al worker su `/inbox?peek=1`, che non svuota le note. Stampa tempi, RSSI, codice HTTP e byte, mai il contenuto. Finisce con `RIASSUNTO NET: Wi-Fi x/n, HTTPS 200 x/n` e `END` |
| `WIFI [opzioni]` | diagnosi: scansione dettagliata (BSSID, canale, auth, cifratura, phy, paese), poi tentativi di connessione con tutti gli eventi, i motivi e la potenza letta dal driver. Opzioni: `p=8.5` (dBm), `ch=9`, `bssid`, `min=wpa`, `pmf=off\|cap\|req`, `ps=0\|1\|2`, `proto=b\|bg\|bgn`, `no11b`, `bw=20\|40`, `cc` (paese IT fisso), `all`, `n=3`, `t=12`, `log=0..3`, `cal`, `ssid=NOME`. Finisce con `RIASSUNTO` e `END` |
| `AP [p=… ch=… t=…]` / `AP sweep ch=9 t=15` | la penna fa da access point `SneakyPen-TEST` (password casuale): dal PC si legge con che RSSI arrivano i beacon. `sweep` scende di potenza a gradini da 20 a 2 dBm |
| `XTAL [ch=… t=…]` | errore del quarzo in ppm rispetto ai beacon dei router vicini |
| `r` | motivo dell'ultimo reset e storia degli avvii, con il numero di brownout |
| `i` / `t` / `c` / `b` / `z` / `h` | IMU grezza / inclinazione / taratura / batteria / deep sleep / aiuto |

`WIFI p=…` e `AP` lasciano il driver alla potenza della prova; non è un problema perché l'uso normale e `NET` la reimpostano sempre.

## Worker Cloudflare (`worker/`)

- URL: https://sneakypen-ai.fedefas-210.workers.dev (account Cloudflare di Federico, deploy con `npx wrangler deploy` dalla cartella `worker`).
- Segreti: `GEMINI_API_KEY` (chiave gratuita di Federico) e `PEN_TOKEN` (deve essere uguale a quello in `secrets.h`).
- `POST /ask`: domanda in text/plain, oppure image/jpeg con la domanda nell'header `X-Question` (Foto a Gemini la manda vuota). Con `X-Math: 1` (firmware 0.6.0 e dopo) usa il prompt `SYSTEM_MATH`: per la matematica passaggi con ogni formula su una riga `$$...$$`, e `cleanMath()` normalizza le formule e rende testo semplice quelle dentro le frasi. Senza l'header (firmware vecchi) risponde come prima. Risponde in testo semplice già pulito per il display.
- Modelli: principale `gemini-3.5-flash-lite` (2-9 s), riserva `gemini-3.6-flash`. Il 03/12 il 3.6 sul piano gratuito andava in 503 o timeout. Timeout di 15 s per modello. L'header `X-Debug` dice quale modello ha risposto e in quanto tempo.
- `/inbox` (KV `NOTES`): `POST` aggiunge una nota in attesa, `GET` le consegna alla penna e svuota, `GET ?peek=1` le mostra senza svuotare, `DELETE` svuota. CORS aperto, protetto dal token.

## Pagina note (`index.html`)

- **Cavo:** Web Serial (Chrome o Edge), filtro USB VID 0x303A. Usa i comandi `HELLO`/`NOTES`/`ADD`/`SET`/`DEL`, un comando alla volta. Durante un'operazione i pulsanti sono disabilitati.
- **Scollega** chiude davvero la porta: prima ferma la lettura, poi libera la scrittura e infine chiude. Prima del 03/12 `port.close()` falliva perché la lettura era ancora agganciata, e COM7 restava occupata finché non si chiudeva la scheda. Lo stesso succedeva dopo un collegamento non riuscito.
- **Wi-Fi:** passa da `/inbox` del worker. Il codice da scrivere nella pagina è il `PEN_TOKEN` e resta nel localStorage del browser.
- **Prove del 03/12:**
  - il protocollo via cavo è stato provato con la penna da uno script con gli stessi segnali, comandi e tempi della pagina (risposte in ~60 ms);
  - la logica della pagina è stata provata con una penna simulata;
  - in Chrome con la penna vera, via cavo, funziona (pagina aperta da localhost);
  - manca la prova di "Scarica dal web".
- Se la penna è occupata (per esempio col Wi-Fi), la pagina dice "la penna non risponde": basta premere Aggiorna quando ha finito. Durante le operazioni Wi-Fi la penna non legge la seriale.

## Problemi aperti

### 1. Wi-Fi: funziona solo a bassa potenza (causa hardware RF)

**Stato al 03/12, firmware 0.3.2:** la penna si connette al router TIM e parla col worker, con la potenza di trasmissione fissa a 5 dBm (`WIFI_TX_QDBM 20` in `config.h`). Con `NET n=10`: Wi-Fi 10/10, HTTPS 200 10/10, connessione + DHCP in 3,3-3,8 s, richiesta HTTPS in 0,6-1,0 s.

Il sintomo era questo: la penna vede TIM-29635992 a -60 dBm (ora sul canale 9, non più 11), ma la connessione si ferma con motivo 2 (AUTH_EXPIRE) o 4 (ASSOC_EXPIRE). Il router non risponde alle trame della penna.

**Cause software escluse**

- C'era un bug vero: `WiFi.setTxPower()` subito dopo `WiFi.mode(WIFI_STA)` non faceva niente, perché il core 3.3.7 la rifiuta finché lo STA non è partito (l'evento STA_START arriva dopo). Le vecchie prove "WIFI 8.5" erano quindi tutte a 20 dBm. Ora `wifiStaOn()` aspetta lo STA_START e `wifiPower()` usa `esp_wifi_set_max_tx_power` e rilegge il valore. Il driver ricorda l'ultima potenza anche a Wi-Fi spento, quindi la penna la reimposta a ogni accensione.
- A 20 dBm (letti dal driver) non si connette mai. Non cambia niente con: `min=wpa` (`setMinSecurity`), `pmf=off`, `ps=0` (`setSleep(false)`), canale e BSSID fissi, paese IT fisso senza 802.11d, scansione di tutti i canali, calibrazione RF rifatta, e nemmeno con tutto insieme.
- Reset: nessun brownout (comando `r`). Col solo USB il 3,3 V arriva da VBUS tramite D1 e l'AP2112K, non dal caricatore, quindi la batteria che manca non c'entra.
- Il router non usa PMF: con `pmf=req` dà motivo 210, ed è normale.

**L'unica cosa che cambia il risultato è la potenza**

| Potenza TX (letta dal driver) | Risultato |
|---|---|
| 20 dBm | mai (motivi 2 e 205) |
| 15 / 11 / 8,5 dBm | mai (motivi 2, 4 e 205) |
| 7 dBm | `WIFI`: 10 su 10 al primo tentativo. `NET`: 5/5, HTTPS in 1,1-2,4 s. Con `no11b` (trame di gestione OFDM) non si connette |
| 5 dBm | `NET`: 18/18, HTTPS in 0,6-1,0 s. Si connette anche con `no11b` |
| 2 dBm | si connette, anche con `no11b` |

**Misure RF**

- Con `AP sweep ch=9 t=15` e il PC che scansiona ogni 5 s: da 20 a 11 dBm il PC **non vede mai** la rete SneakyPen-TEST, la vede solo da 8,5 dBm in giù (da -36 a -58 dBm). Quindi quello che la penna trasmette ad alta potenza non riesce a decodificarlo nessuno, non solo il router.
- La ricezione è buona: penna e PC vedono il router a circa -60 dBm.
- Con `XTAL` il quarzo della penna risulta a +10,9 ppm rispetto al router TIM, e tra +12 e +24 ppm rispetto ad altri router. È dentro la tolleranza, quindi non è la causa. La misura però è fatta in ricezione: durante la trasmissione la penna non può misurarlo.

**Verdetto: è l'hardware RF, non il software.** Un'antenna solo poco efficiente farebbe perdere segnale a tutte le potenze, e alzare la potenza aiuterebbe. Qui succede il contrario: ad alta potenza il segnale si rompe, sotto ~8 dBm funziona. È il comportamento di un amplificatore che distorce, o oscilla, su un carico molto disadattato. Sulla scheda R16 è uno 0 Ω e C19 non è montato, quindi l'antenna non è accordata.

**Da fare sull'hardware.** Dopo ogni modifica rifare `WIFI p=20 n=3`, `AP sweep ch=9 t=15` con la scansione dal PC, e `NET n=5`.

1. Montare R16 come induttanza da 6,8 nH 0402 (Murata LQG15HS6N8J02D, LCSC C77110) e accordare C19, partendo dal datasheet Walsin e meglio ancora con un VNA. Se poi a 20 dBm si connette, rimettere `WIFI_TX_QDBM 0`.
2. Se non basta:
   - oscilloscopio su +3V3 (TP5) durante `AP p=20`, per vedere cali di tensione nei picchi di trasmissione;
   - SDR o analizzatore di spettro vicino alla penna a 20 dBm: se lo spettro si allarga è l'amplificatore che distorce, se si sposta è il quarzo disturbato (Y1 è a ~7 mm dall'antenna).
3. Prossima revisione del PCB: quarzo più lontano dall'antenna, pista d'antenna a 50 Ω con massa sotto, C15/C16 giusti per il quarzo (vedi `hardware.md`).

A 5 dBm la portata è ridotta: lontano dal router la penna può vedere la rete ma non riuscire a connettersi. Si può salire a 7 dBm (`WIFI_TX_QDBM 28`, provando prima con `NET p=7`). Sopra 7 dBm non si connette.

### 2. Movimento IMU da affinare

- Con la ripetizione continua (versione 0.1) il cursore "si muoveva da solo". Ora è a scatti; da provare sulla penna.
- Tastiera con inclinazione forte: nella 0.3.4 portava subito in fondo alla riga ed era troppo veloce. Dalla 0.3.5 avanza di un tasto ogni 0,5 s finché tieni inclinato. Soglia (0,55 g) e velocità (0,5 s) confermate il 03/12/2026.
- Si regola in `config.h`: `NAV_FAR` è la soglia, `NAV_REPEAT_MS` la velocità. Il comando `t` stampa l'inclinazione (in g) mentre muovi la penna, così si vede a quanto arrivi.
- Taratura salvata: X = asse 1 (segno -1), Y = asse 2 (segno +1). Se le direzioni sono sbagliate, si rifà da Impostazioni.

### 3. Camera: flat con i pin rovesciati (risolto il 15/12 con un adattatore)

**Prove del 15/12 (v0.4.1 e poi v0.4.2, flat rigirato con un adattatore):**

- `CAM pin`: nessun pin fermo a tensione intermedia (sparito il segnale del flat rovesciato); a camera spenta i pin sono tenuti dal modulo, quindi il flat tocca.
- `CAM`: `camera ok, PID 0x26` (OV2640), anche con la 0.4.2.
- `SNAP`: JPEG 1600x1200 da 106 KB, immagine vera (un po' verdina e fuori fuoco perché troppo vicina; fuoco a ~20 cm e colori da controllare).
- `FOTO`: foto 220 KB in 1,1 s, Wi-Fi in 4,4 s (RSSI -69, 5 dBm), invio e risposta HTTP 200 in 13 s; Gemini descrive bene la foto. Nessun brownout (`r`).
- Non ancora provato a mano sulla penna: la voce di menu "Foto a Gemini" col mirino.

Sotto, la diagnosi del 10/12 col flat originale.

#### Diagnosi del 10/12

**Senza adattatore il flat non va inserito**: le alimentazioni del modulo finiscono sui pin sbagliati. Prima di provare un collegamento nuovo conviene lanciare `CAM pin` (accende la camera per ~0,2 s) e controllare che nella riga in mV non ci siano pin fermi con i due valori quasi uguali.

**Cosa si è visto** (v0.4.1, camera collegata):

- **`CAM`:** sul bus SCCB non risponde nessuno. 0x21, 0x30, 0x3c e la scansione completa danno NACK a 10, 100 e 300 ms dopo XCLK. VSYNC, HREF, PCLK e D7 non si muovono. Non cambia niente con XCLK a 8, 10 o 20 MHz, né con 50-1000 ms di attesa dopo l'accensione.
- **Errore 0x106 del driver:** "Detected camera not supported" non vuol dire che qualcuno risponde. Esce uguale anche con il bus spostato su due pin scollegati (41/42).
- **Lato scheda è tutto a posto:**
  - SIOD/SIOC salgono a 1 a camera accesa, quindi Q3 e i pull-up funzionano;
  - XCLK c'è davvero sul pin (1995 cambi su 2000 letture);
  - i pin del firmware sono quelli dello schema;
  - U6, U7, Q3, R18, R19 e J3 risultano montati da JLCPCB.
- **`CAM pin`:** il flat tocca, perché a camera spenta diversi pin sono tenuti bassi, cosa che un pin scollegato non fa. Ma a camera accesa due soli pin di J3 restano fermi a tensioni che un'uscita a 3,3 V non dà: J3.14 (Y8) a ~1,8 V e J3.21 (Y3) a ~0,7 V.

**Ipotesi principale, che regge dopo la prova di controllo:** il flat arriva con i pin in ordine rovesciato, cioè il pin n del modulo va sul pin 25-n di J3. Sarà confermata del tutto quando un modulo col flat rovesciato risponderà `PID 0x26`.

- **Cosa spiega:** i pin 14 e 21 di J3 finirebbero proprio su DOVDD e AVDD del modulo, le due tensioni ferme che si vedono.
- **Cosa comporta:** la massa del modulo finirebbe sui 1,2 V e l'alimentazione del suo core (DVDD) a massa.
- **Perché non è un errore di inserimento:** J3 (Hirose FH12-24S-0.5SH) secondo DigiKey ha i contatti in basso, verso la scheda, e il flat entra in un solo verso. Il problema è il lato dei contatti del flat, che non va d'accordo con questo connettore.
- **Dove sta il pin 1:** il pin 1 di J3 è verso il centro della scheda (display), il 24 verso il tasto.

**Il modulo potrebbe essere stato stressato:** è stato acceso così una decina di volte per pochi decimi di secondo, e una volta per 4 s.

**Prova di controllo, fatta il 10/12 col flat tolto** (`CAM pin` due volte, risultati uguali):

- **Nessun pin è tenuto:** tutti `-`, sia a camera spenta sia accesa. SIOD/SIOC fanno come prima: 0 a camera spenta, 1 accesa, per via dei pull-up.
- **I due pin fermi sono spariti:** J3.14 dà 85/2250 mV e J3.21 423/2357 mV, valori distanti come quelli di un pin scollegato.
- **Conclusione:** lato scheda i pin sono puliti e le tensioni ferme venivano dal modulo. Con il flat inserito i contatti toccano, perché a camera spenta diversi pin erano tenuti bassi. L'ipotesi del flat rovesciato regge.
- **Taratura della colonna in mV:** un pin scollegato dà ~0,1-0,4 V dopo il pull-down e ~2,2-2,4 V dopo il pull-up (XCLK 0,2/3,1 V). Un pin tenuto dà due valori vicini.
- **Regolatori, ancora da misurare:** col flat tolto si misurano in sicurezza, con `CAM on`, 2,8 V (U6) e 1,2 V (U7). Poi `CAM off`.

**Rimedi possibili:** da scegliere dopo la prova di controllo e dopo aver identificato il modulo (sigla, foto, su quale faccia ha i contatti dorati).

- **Modulo con il flat rovesciato:** un modulo OV2640 con i contatti del flat sull'altra faccia. Se risponde `camera ok, PID 0x26`, è anche la conferma vera.
- **Connettore con contatti in alto:** sostituire J3 con l'FH12A-24S-0.5SH, dopo aver controllato che l'impronta sia la stessa.
- **Prossima revisione del PCB:** invertire l'ordine dei pin di J3, oppure usare il connettore con i contatti in alto.

Niente modifiche a J3 o allo schema finché un modulo col flat rovesciato non dà `PID 0x26`.

### 4. Da fare

- Provare "Scarica dal web": note mandate dalla pagina e scaricate dalla penna via Wi-Fi. `NET` prova già il collegamento col worker.
- Camera (funziona dal 15/12, vedi "Problema 3"): provare a mano la voce "Foto a Gemini" col mirino, poi `SNAP` (salvare il JPEG e controllare fuoco a ~20 cm, orientamento con `CAM_VFLIP`/`CAM_HMIRROR`, leggibilità del testo), poi `FOTO` (quanto ci mette l'invio a 5 dBm) e il flusso completo Foto e domanda dal menu. Se l'invio è lento o fallisce si abbassano `CAM_FRAME`/`CAM_JPEG_Q`, non si alza la potenza Wi-Fi.
- Se al momento dello scatto o dell'invio compare BROWNOUT nel reset reason, il 3,3 V cala: controllare C29/bulk e i tempi di accensione.
- HTTPS con `setInsecure()`: per il prodotto va verificato il certificato (bundle CA).
- Centratura del buco del display nella scocca: c'era uno sketch di test con punti, cornice e righello (`Downloads\SneakyPen_S3\firmware\sneakypen_dots` sul PC).
