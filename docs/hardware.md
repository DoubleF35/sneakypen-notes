# SneakyPen S3: hardware (rev I, PCB da 60 mm; la versione da 71 mm con C29 ha gli stessi pin)

## Microcontrollore

ESP32-S3FH4R2: 4 MB di flash QIO e 2 MB di PSRAM quad nel chip, quarzo da 40 MHz (Y1 SL201640M12P, C15/C16 = 18 pF). I GPIO 26-32 sono occupati da flash e PSRAM.

- Attenzione: nella netlist e nella BOM di produzione C15/C16 sono da **12 pF**, non 18.
- Se il quarzo vuole un carico di 12 pF (come fa pensare il codice "12P"), con 12 pF il carico è basso e il quarzo va un po' veloce. È compatibile con la misura `XTAL`: +11 ppm rispetto al router.
- È dentro la tolleranza e non è la causa del problema Wi-Fi. Nella prossima revisione vanno però messi 18 pF, dopo averli verificati col datasheet del quarzo.

## Pin

| Funzione | GPIO | Note |
|---|---|---|
| Camera XCLK / PCLK / VSYNC / HREF | 10 / 13 / 38 / 47 | |
| Camera D0..D7 (Y2..Y9) | 15, 17, 18, 16, 14, 12, 11, 48 | |
| Camera SIOD / SIOC (SCCB) | 40 / 39 | pull-up 4,7k su CAM_3V3, usare la porta I2C 1 |
| Camera PWDN / RESET | -1 / -1 | fissi (GND / CAM_3V3 con 10k) |
| Camera CAM_EN_N | 21 | LOW = camera accesa, spenta di default (pull-up 100k) |
| Connettore camera J3 | - | Hirose FH12-24S-0.5SH (contatti in basso, verso la scheda), sul lato inferiore. Pin 1 verso il centro della scheda (display), pin 24 verso il tasto. Con il modulo arrivato il 10/12 i pin sembrano arrivare rovesciati: vedi "Problema 3" in `docs/HANDOFF.md` |
| I2C SDA / SCL | 5 / 6 | OLED 0x3C + IMU 0x6A, pull-up 4,7k |
| IMU INT1 | 4 | INT2 non collegato |
| Tasto | 1 | premuto = LOW, pull-up esterno 100k, va bene per ext0 wake |
| VBAT_SENSE | 2 | ADC1_CH1, partitore 1M/1M: Vbat = mV x 2 |
| VBUS_DET | 7 | ADC1_CH6, partitore 100k/150k: con USB ~3,0 V |
| USB D- / D+ | 19 / 20 | USB nativa, non riconfigurarli |
| UART0 TX / RX | 43 / 44 | su TP3 / TP4, log del bootloader a 115200 |
| BOOT | 0 | su TP2, pull-up 10k |
| EN | - | su TP1, 10k + 1 µF |
| Strapping | 45 | pull-down 10k, da non toccare |
| Non collegati | 3, 8, 9, 33-37, 41, 42, 46 | |

- OLED 0,91" SSD1306 128x32 su J4 (1 GND, 2 3V3, 3 SCL, 4 SDA).
- IMU LSM6DSO: SA0 a GND, CS a 3V3, WHO_AM_I 0x0F = 0x6C.

## Alimentazione

- USB 5 V → D1 B5819W → VSYS. Senza USB la batteria arriva su VSYS tramite Q2 AO3401A.
- VSYS → AP2112K-3.3 (600 mA) → +3V3, **sempre acceso**: per "spegnere" la penna si va in deep sleep e la si sveglia col tasto.
- Carica: MCP73831, corrente = 1000/R5 (kΩ). R5 = 3,3k (300 mA) per la 13450, 10k (100 mA) per una LiPo da ~200 mAh. STAT non collegato.
- Protezione DW01A + FS8205A: stacca la cella solo verso 2,4 V. Il firmware va in deep sleep sotto 3,3 V.
- Camera: Q3 (GPIO21 LOW) → CAM_3V3 → U6 2,8 V (MIC5365-2.8) e U7 1,2 V (TLV70012DCKR).
- Test point: TP5 +3V3, TP6 GND, TP7 BAT_P. Batteria su J2: pad 1 +, pad 2 −.

## Antenna

- Walsin RFANT3216120A5T (il Johanson 2450AT18A100E è esaurito). Da solo risuona a ~2,9 GHz.
- **R16 va montata come induttanza da 6,8 nH 0402 (Murata LQG15HS6N8J02D, LCSC C77110) al posto dello 0 Ω.** Il valore va affinato con un VNA o confrontando l'RSSI. C19 fa parte della rete di accordo.
- Da verificare: nel foglio di JLCPCB "COMPONENTI ASSEMBLATI" (cartella della versione da 71 mm) R16 risulta abbinata alla LQG15HS6N8J02D (6,8 nH, C77110), non a uno 0 Ω. Controllare cosa è montato davvero.
- Sulla scheda attuale R16 è uno 0 Ω e C19 non è montato. Il risultato (03/12) è che la penna trasmette pulito solo fino a ~7 dBm: da 8,5 dBm in su né il router né il PC decodificano le sue trame. Per questo il firmware limita la potenza a 5 dBm (`WIFI_TX_QDBM`). Misure e prove sono in `HANDOFF.md`, "Problema 1".
- Nelle BOM di produzione AE1 è ancora indicato come Johanson 2450AT18A100: controllare quale antenna è davvero montata.
- Il quarzo Y1 è a ~6 mm da R16/C19 e a ~7 mm dall'antenna.
- Antenna in fondo al PCB con 4,8 mm di zona senza rame. Nella versione da 71 mm la pista dell'antenna corre per ~12 mm senza massa sotto.
- La batteria vicino all'antenna può far perdere 5-10 dB: tenerla ad almeno 5-10 mm.

## Consumi stimati

Una domanda ~0,3 mAh; in attesa con Wi-Fi 30-50 mA, senza 10-15 mA; deep sleep ~0,1 mA.
