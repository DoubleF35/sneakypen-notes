# SneakyPen

Penna AI con ESP32-S3, OLED 128x32, IMU LSM6DSO e un tasto. Leggi prima `docs/HANDOFF.md` (stato, come si compila, problemi aperti) e `docs/hardware.md` (pin, alimentazione, antenna).

- Firmware: `firmware/SneakyPen/` (sketch Arduino, codice in `SneakyPen_main.cpp`, parametri in `config.h`). Prima di compilare serve `secrets.h` (vedi `secrets.h.example`); non metterlo mai nel repo, il repo è pubblico.
- Worker Cloudflare: `worker/` (deploy con `npx wrangler deploy`). I segreti restano su Cloudflare.
- Pagina note: `index.html` in radice, pubblicata con GitHub Pages.
- Compilazione con arduino-cli, core esp32 3.3.7, libreria U8g2; FQBN e comandi in `docs/HANDOFF.md`. La penna è su COM7; se COM7 sparisce è in deep sleep: premere il tasto.
- Per vedere cosa succede usa il monitor seriale a 115200 (comandi `WIFI`, `HELLO`, `NOTES`, `i`, `t`, `c`, `b`).
- Testi e commenti in italiano. Commit senza "Co-Authored-By" e senza link a Claude.
