# SneakyPen

Penna AI con ESP32-S3, OLED 128x32, IMU LSM6DSO, camera OV2640 e un tasto. Leggi prima `docs/HANDOFF.md` (stato, come si compila, problemi aperti) e `docs/hardware.md` (pin, alimentazione, antenna).

- Firmware: `firmware/SneakyPen/` (sketch Arduino, codice in `SneakyPen_main.cpp`, parametri in `config.h`). Prima di compilare serve `secrets.h` (vedi `secrets.h.example`); non metterlo mai nel repo, il repo è pubblico.
- Worker Cloudflare: `worker/` (deploy con `npx wrangler deploy`). I segreti restano su Cloudflare.
- Pagina note: `index.html` in radice, pubblicata con GitHub Pages.
- Compilazione con arduino-cli, core esp32 3.3.7, libreria U8g2; FQBN e comandi in `docs/HANDOFF.md`. La penna è su COM7. Finché non c'è la batteria `AUTO_SLEEP` è 0 e la penna non va in deep sleep da sola. Se COM7 sparisce è in deep sleep (menu Spegni o comando `z`): premere il tasto.
- Per vedere cosa succede usa il monitor seriale a 115200. Comandi: `HELLO`, `NOTES`, `CAM`, `SNAP`, `FOTO`, `NET`, `WIFI`, `AP`, `XTAL`, `r`, `i`, `t`, `c`, `b`; dettagli in `docs/HANDOFF.md`.
- Wi-Fi: la potenza di trasmissione è limitata a 5 dBm (`WIFI_TX_QDBM` in `config.h`) per un problema hardware RF: l'antenna non è accordata e sopra ~8 dBm la penna non si connette. Non alzarla senza rifare `WIFI p=20`, `AP sweep` e `NET`. Vedi "Problema 1" in `docs/HANDOFF.md`.
- Testi e commenti in italiano. Commit senza "Co-Authored-By" e senza link a Claude.
- Tieni sempre tutto pubblicato e aggiornato: dopo ogni modifica che compila, aggiorna `README.md` e `docs/HANDOFF.md` (scrivendo cosa è stato provato sulla penna e cosa no), poi commit e push su `main`, così ogni sessione parte dall'ultima versione e GitHub Pages pubblica la pagina giusta. Prima del push fai `git fetch` e unisci quello che è arrivato su `main`; mai push forzati.
