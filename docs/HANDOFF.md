# SneakyPen: stato del software e problemi aperti (aggiornato al 10/12/2026, firmware v0.4)

Documento di passaggio per lavorarci con Claude Code. Riassume cosa c'è, come si compila e cosa non funziona ancora.

## Cos'è la penna

Penna AI per studenti (anche DSA). Si scrive una domanda (in futuro si fotografa il foglio), la risposta arriva sul display.

- MCU: ESP32-S3FH4R2 (4 MB flash QIO, 2 MB PSRAM quad), quarzo 40 MHz, USB-C nativa (sul PC di Federico è COM7).
- Display: OLED 0,91" SSD1306 128x32 su I2C 0x3C (SDA 5, SCL 6).
- IMU: LSM6DSO su I2C 0x6A, INT1 su GPIO4. WHO_AM_I 0x0F = 0x6C.
- Un solo tasto su GPIO1 (premuto = LOW, va bene per il risveglio dal deep sleep).
- Batteria su GPIO2 (partitore 1M/1M, x2), USB presente su GPIO7 (partitore 100k/150k).
- Camera OV2640 non ancora montata (alimentazione con GPIO21 LOW).
- Antenna chip Walsin RFANT3216120A5T con rete di accordo R16/C19. Vedi "Problema 1".
- Mappa completa dei pin in `firmware/SneakyPen/sneakypen_pins.h` e in `docs/hardware.md`.

## Cosa c'è in questo repo

| Cartella | Cosa |
|---|---|
| `index.html` | Pagina note (GitHub Pages: https://federicofassio.it/sneakypen-notes/) |
| `firmware/SneakyPen/` | Firmware v0.4 (sketch Arduino: `SneakyPen.ino` vuoto + `SneakyPen_main.cpp`) |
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
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashMode=qio,FlashSize=4M,PSRAM=enabled,PartitionScheme=huge_app --output-dir build firmware/SneakyPen
arduino-cli upload  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashMode=qio,FlashSize=4M,PSRAM=enabled,PartitionScheme=huge_app -p COM7 --input-dir build firmware/SneakyPen
```

- La compilazione richiede 2-4 minuti.
- Se l'upload dice che COM7 non esiste, la penna è in deep sleep (si addormenta dopo 3 minuti): premi il tasto.
- Il codice sta in un `.cpp` e non nell'`.ino` perché i prototipi generati in automatico dall'IDE rompevano i tipi (AxisNav, Ev, Net).

## Novità della v0.4: camera

- Voce di menu **Foto e domanda**: scrivi la domanda (facoltativa: OK a vuoto = "spiega quello che c'è nel foglio"), si apre il mirino, tasto = scatta, pressione lunga = indietro.
- **Mirino:** OV2640 in scala di grigi QQVGA (160x120, 2 buffer, grab latest), disegnato in 43x32 px a sinistra del display con retino Bayer 4x4 e livelli automatici.
- **Scatto:** la camera viene riavviata in JPEG `CAM_FRAME` (UXGA 1600x1200) qualità `CAM_JPEG_Q` (10). Scarta `CAM_SKIP_FRAMES` fotogrammi per l'esposizione, aspetta che la penna sia ferma (IMU, max 1,2 s), copia il JPEG in PSRAM e **spegne la camera prima di accendere il Wi-Fi**, così non tirano corrente insieme.
- **Invio:** POST `image/jpeg` al worker `/ask`, domanda nell'header `X-Question` (URL-encoded), timeout 60 s.
- **Accensione/spegnimento:** GPIO21 LOW, 50 ms, `esp_camera_init` con SCCB sulla porta I2C 1 (la 0 è di display e IMU). Allo spegnimento `esp_camera_deinit` e **tutti i pin della camera in ingresso**, altrimenti la camera si alimenta dai pin.
- Impostazioni in `config.h`: `CAM_FRAME`, `CAM_JPEG_Q`, `CAM_XCLK_HZ`, `CAM_SKIP_FRAMES`, `CAM_VFLIP`, `CAM_HMIRROR`.
- Comandi seriali nuovi: `CAM` (accende la camera e stampa il PID, l'OV2640 è 0x26) e `SNAP` (scatta e manda il JPEG in base64: `JPEG <byte>`, righe da 76 caratteri, `END`). Servono a provare camera, messa a fuoco e inquadratura anche senza Wi-Fi.
- Compilata il 10/12 con arduino-cli 1.4.1 e core esp32 3.3.7: 1.230.251 byte (39%), RAM globale 60 KB. **Non ancora provata sulla penna.**

## Cosa fa il firmware (dalla v0.3)

- **Grafica (U8g2):** all'avvio occhi furtivi, poi la penna scrive "SneakyPen". Menu a carosello con icone 16x16. Barra di stato con batteria, USB e Wi-Fi. Durante le attese gli occhi si guardano intorno (task FreeRTOS separato), allo spegnimento si chiudono.
- **Comandi:** tasto breve = scegli, tasto lungo (600 ms) = indietro. La barra sotto il titolo si riempie mentre tieni premuto.
- **Movimento a scatti:** un'inclinazione oltre ~15° (0,25 g rispetto alla posizione di partenza, tenuta 120 ms) fa un passo. Per il passo dopo bisogna tornare dritti. Il riferimento segue piano la mano quando la penna è quasi dritta. Parametri in `config.h`: `NAV_DEAD`, `NAV_HOLD_MS`, `IMU_ALPHA`.
- **Taratura:** al primo avvio, in 3 passi (posizione di lettura, inclina a destra, inclina in giù). Si salva in NVS e si rifà da Impostazioni.
- **Menu:** Chiedi a Gemini, Foto e domanda, Note, Wi-Fi, Impostazioni, Info, Spegni.
- **Tastiera:** 3 righe x 16 tasti da 8x8 px nella parte bassa. Pagine minuscole, maiuscole e simboli con le accentate; tasti spazio, cancella e OK.
- **Wi-Fi:** fino a 4 reti in NVS. Al primo avvio salva `DEFAULT_WIFI_SSID` da `secrets.h`. Il Wi-Fi si accende solo quando serve.
- **Gemini:** POST text/plain al worker `/ask` con l'header `X-Pen-Token`. La risposta si scorre e non viene salvata.
- **Note:** su LittleFS (`/notes.txt`, una per riga, al massimo 50). Il menu Note ha Nuova nota, Scarica dal web e l'elenco (leggi, modifica, elimina).
- **Deep sleep:** dopo 3 minuti, dal menu, oppure con batteria sotto 3,3 V. Si risveglia col tasto.

### Comandi seriali (115200, una riga per comando)

| Comando | Risposta |
|---|---|
| `HELLO` | `SNEAKYPEN 0.4` |
| `NOTES` | `NOTE <i> <testo>` per ogni nota, poi `END` |
| `ADD <testo>` / `SET <i> <testo>` / `DEL <i>` | `OK` o `ERR ...` |
| `CAM` | accende la camera, stampa `camera ok, PID 0x26` (o `NON trovata`) e la rispegne |
| `SNAP` | scatta in UXGA e stampa `JPEG <byte>`, il JPEG in base64 a righe, `END` |
| `WIFI` oppure `WIFI 8.5` | scansione delle reti con RSSI, prova a connettersi alle reti salvate (eventualmente con potenza TX ridotta), stampa stato, motivo della disconnessione e RSSI, poi `END` |
| `i` / `t` / `c` / `b` / `z` / `h` | IMU grezza / inclinazione / taratura / batteria / deep sleep / aiuto |

## Worker Cloudflare (`worker/`)

- URL: https://sneakypen-ai.fedefas-210.workers.dev (account Cloudflare di Federico, deploy con `npx wrangler deploy` dalla cartella `worker`).
- Segreti: `GEMINI_API_KEY` (chiave gratuita di Federico) e `PEN_TOKEN` (deve essere uguale a quello in `secrets.h`).
- `POST /ask`: domanda in text/plain, oppure image/jpeg con la domanda nell'header `X-Question` (per la camera futura). Risponde in testo semplice già pulito per il display.
- Modelli: principale `gemini-3.5-flash-lite` (2-9 s), riserva `gemini-3.6-flash`. Il 03/12 il 3.6 sul piano gratuito andava in 503 o timeout. Timeout di 15 s per modello. L'header `X-Debug` dice quale modello ha risposto e in quanto tempo.
- `/inbox` (KV `NOTES`): `POST` aggiunge una nota in attesa, `GET` le consegna alla penna e svuota, `GET ?peek=1` le mostra senza svuotare, `DELETE` svuota. CORS aperto, protetto dal token.

## Pagina note (`index.html`)

- **Cavo:** Web Serial (Chrome o Edge), filtro USB VID 0x303A. Usa i comandi `HELLO`/`NOTES`/`ADD`/`SET`/`DEL`.
- **Wi-Fi:** passa da `/inbox` del worker. Il codice da scrivere nella pagina è il `PEN_TOKEN` e resta nel localStorage del browser.
- Non ancora provata con la penna: si è provato solo il worker dal PC.

## Problemi aperti

### 1. Il Wi-Fi non si connette (priorità alta)

Risultato del comando `WIFI`:

```
TIM-29635992   RSSI -61  canale 11  auth 3 (WPA2)
Wi-Fi TIM-29635992: non connesso (stato 6, motivo 2, RSSI -70)
con WIFI 8.5:  motivo 4      con WIFI 15:  motivo 2
```

- La penna **riceve** bene: vede le reti a -51/-61 dBm.
- La connessione però si ferma all'autenticazione o all'associazione (motivo 2 AUTH_EXPIRE, motivo 4 ASSOC_EXPIRE). Il router non risponde, quindi probabilmente non riceve quello che trasmette la penna. Con una password sbagliata si vedrebbe invece il motivo 15 (4WAY_HANDSHAKE_TIMEOUT) o 204/202.
- **Ipotesi principale: antenna non accordata.** Il Walsin RFANT3216120A5T da solo risuona intorno ai 2,9 GHz. **R16 deve essere un'induttanza da 6,8 nH 0402** (Murata LQG15HS6N8J02D, LCSC C77110) e non uno 0 Ω. Da verificare cosa è montato.
- Altre cose da escludere:
  - alimentazione: picco di corrente in trasmissione, si vedrebbe un BROWNOUT nel reset reason;
  - `WiFi.setTxPower` chiamato prima di `WiFi.mode(WIFI_STA)`: nella prima prova a 8,5 dBm la scansione riportava ancora 80 qdBm, quindi va controllato che la potenza venga davvero applicata prima di `begin()`;
  - compatibilità del router (WPA2/WPA3 misto, PMF): provare `WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK)` e un hotspot del telefono a 2,4 GHz vicino alla penna. Su iPhone serve "Massimizza compatibilità", su Android la banda 2,4 GHz.
- Prova consigliata: hotspot a 2,4 GHz a 20-30 cm. Se si connette lì ma non al router, è il link radio (antenna). Se non si connette neanche lì, è software o alimentazione.

### 2. Movimento IMU da affinare

- Con la ripetizione continua (versione 0.1) il cursore "si muoveva da solo". Ora è a scatti; da provare sulla penna.
- Taratura salvata: X = asse 1 (segno -1), Y = asse 2 (segno +1). Se le direzioni sono sbagliate, si rifà da Impostazioni.

### 3. Da fare

- Provare la pagina note via cavo e via Wi-Fi (quando il Wi-Fi funzionerà).
- Provare la camera sulla penna: `CAM`, poi `SNAP` (salvare il JPEG e controllare fuoco a ~20 cm, orientamento con `CAM_VFLIP`/`CAM_HMIRROR`, leggibilità del testo), poi il flusso completo Foto e domanda.
- Se al momento dello scatto o dell'invio compare BROWNOUT nel reset reason, il 3,3 V cala: controllare C29/bulk e i tempi di accensione.
- HTTPS con `setInsecure()`: per il prodotto va verificato il certificato (bundle CA).
- Centratura del buco del display nella scocca: c'era uno sketch di test con punti, cornice e righello (`Downloads\SneakyPen_S3\firmware\sneakypen_dots` sul PC).
