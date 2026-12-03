// SneakyPen: impostazioni del firmware
#pragma once

// token del worker e Wi-Fi di fabbrica: in secrets.h (non sta nel repo, vedi secrets.h.example)
#include "secrets.h"

#define FW_VERSION      "0.3"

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
