// SneakyPen: impostazioni del firmware
#pragma once

// token del worker e Wi-Fi di fabbrica: in secrets.h (non sta nel repo, vedi secrets.h.example)
#include "secrets.h"

#define FW_VERSION      "0.6.0"

// worker Cloudflare che parla con Gemini (la chiave Gemini sta solo li')
#define WORKER_URL      "https://sneakypen-ai.fedefas-210.workers.dev/ask"

// Potenza di trasmissione Wi-Fi in quarti di dBm (il driver accetta 8..84 e la arrotonda ai suoi gradini:
// 20 = 5 dBm, 28 = 7 dBm, 34 = 8,5 dBm, 44 = 11 dBm, 80 = 20 dBm; 0 = massima, 20 dBm).
// Su questa scheda da ~8 dBm in su il segnale esce distorto: il router non decodifica le trame e la
// connessione fallisce con AUTH_EXPIRE/ASSOC_EXPIRE (motivi 2 e 4). Prova "NET" (Wi-Fi + HTTPS al worker):
// 8,5 dBm 0/2; 7 dBm 5/5 con HTTPS in 1,1-2,4 s; 5 dBm 18/18 con HTTPS in 0,6-1,0 s. Uso 5 dBm: piu' margine
// e piu' veloce. Quando la rete d'antenna (R16/C19) sara' sistemata, rimettere 0 e verificare con
// "WIFI p=20", "AP sweep" e "NET".
#define WIFI_TX_QDBM    20

#define AUTO_SLEEP      0                      // 1 = deep sleep automatico (inattivita' e batteria scarica); 0 = mai, finche' non c'e' la batteria
#define SLEEP_AFTER_MS  (3UL * 60UL * 1000UL)  // con AUTO_SLEEP 1: deep sleep dopo 3 minuti senza usarla
#define MAX_WIFI_NETS   4
#define MAX_NOTES       50
#define MAX_TEXT_LEN    200                    // caratteri massimi di domanda o nota

// movimento: inclinazione (in g rispetto alla posizione di partenza)
#define NAV_DEAD        0.25f  // inclinazione che fa fare un passo (~15 gradi)
#define NAV_FAR         0.55f  // tastiera: inclinazione forte (~33 gradi) = il cursore continua ad avanzare
#define NAV_REPEAT_MS   500    // tastiera: con l'inclinazione forte avanza di un tasto ogni 0,5 s
#define NAV_HOLD_MS     120    // l'inclinazione deve durare cosi' tanto prima del primo passo
#define BTN_LONG_MS     600    // pressione lunga = indietro
#define BTN_DOUBLE_MS   300    // doppio clic: il secondo clic deve arrivare entro questo tempo (= OK)
#define IMU_ALPHA       0.12f  // filtro: piu' basso = piu' stabile ma piu' lento

// camera OV2640
#define CAM_FRAME       FRAMESIZE_UXGA   // 1600x1200: a ~20 cm circa 20 px per lettera
#define CAM_JPEG_Q      10               // 0-63, piu' basso = piu' qualita' (e piu' byte)
#define CAM_XCLK_HZ     20000000
#define CAM_SKIP_FRAMES 3                // fotogrammi scartati dopo l'accensione (esposizione)
#define CAM_VFLIP       0                // se la foto esce capovolta metti 1
#define CAM_HMIRROR     0                // se la foto esce specchiata metti 1
