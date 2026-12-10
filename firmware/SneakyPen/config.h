// SneakyPen: impostazioni del firmware
#pragma once

// token del worker e Wi-Fi di fabbrica: in secrets.h (non sta nel repo, vedi secrets.h.example)
#include "secrets.h"

#define FW_VERSION      "0.4"

// worker Cloudflare che parla con Gemini (la chiave Gemini sta solo li')
#define WORKER_URL      "https://sneakypen-ai.fedefas-210.workers.dev/ask"

#define SLEEP_AFTER_MS  (3UL * 60UL * 1000UL)  // deep sleep dopo 3 minuti senza usarla
#define MAX_WIFI_NETS   4
#define MAX_NOTES       50
#define MAX_TEXT_LEN    200                    // caratteri massimi di domanda o nota

// movimento: inclinazione (in g rispetto alla posizione di partenza)
#define NAV_DEAD        0.25f  // inclinazione che fa fare un passo (~15 gradi)
#define NAV_HOLD_MS     120    // l'inclinazione deve durare cosi' tanto prima del primo passo
#define BTN_LONG_MS     600    // pressione lunga = indietro
#define IMU_ALPHA       0.12f  // filtro: piu' basso = piu' stabile ma piu' lento

// camera OV2640
#define CAM_FRAME       FRAMESIZE_UXGA   // 1600x1200: a ~20 cm circa 20 px per lettera
#define CAM_JPEG_Q      10               // 0-63, piu' basso = piu' qualita' (e piu' byte)
#define CAM_XCLK_HZ     20000000
#define CAM_SKIP_FRAMES 3                // fotogrammi scartati dopo l'accensione (esposizione)
#define CAM_VFLIP       0                // se la foto esce capovolta metti 1
#define CAM_HMIRROR     0                // se la foto esce specchiata metti 1
