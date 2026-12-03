# SneakyPen

Firmware, server e pagina note della SneakyPen, la penna AI con ESP32-S3.

- **Pagina note:** https://federicofassio.it/sneakypen-notes/ (`index.html`). Mette note sulla penna col cavo USB (Chrome/Edge, Web Serial) o via Wi-Fi (sulla penna: *Note → Scarica dal web*).
- **Firmware:** `firmware/SneakyPen/` (v0.3: menu con icone, tastiera mossa con l'IMU, Wi-Fi, note, domande a Gemini).
- **Worker Cloudflare:** `worker/` (domande a Gemini e note in arrivo dalla pagina).
- **Stato e problemi aperti:** `docs/HANDOFF.md`. **Hardware:** `docs/hardware.md`.

I segreti (token della penna, password Wi-Fi, chiave Gemini) non stanno nel repo: vedi `firmware/SneakyPen/secrets.h.example`.
