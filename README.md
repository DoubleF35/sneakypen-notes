# SneakyPen

Firmware, server e pagina note della SneakyPen, la penna AI con ESP32-S3: display OLED 128x32, IMU per muoversi inclinando la penna, un tasto e una camera OV2640 per fotografare il foglio.

## Cosa fa

- **Chiedi a Gemini:** scrivi la domanda con la tastiera sul display e la risposta arriva sul display.
- **Foto e domanda:** inquadri il foglio col mirino sul display, scatti e Gemini risponde alla domanda sulla foto. Se non scrivi niente, spiega quello che c'è nel foglio.
- **Note:** salvate sulla penna. Si mettono anche dalla pagina web, col cavo USB o via Wi-Fi.
- **Wi-Fi:** fino a 4 reti salvate. Per un problema dell'antenna la potenza è limitata a 5 dBm, quindi la portata è ridotta.

## Dove sta cosa

- **Firmware:** `firmware/SneakyPen/` (v0.4.1). Si compila con arduino-cli e core esp32 3.3.7; i comandi sono in `docs/HANDOFF.md`.
- **Pagina note:** https://federicofassio.it/sneakypen-notes/ (`index.html`). Funziona col cavo USB (Chrome/Edge, Web Serial) o via Wi-Fi (sulla penna: *Note → Scarica dal web*).
- **Worker Cloudflare:** `worker/` (domande e foto a Gemini, note in arrivo dalla pagina).
- **Stato, prove e problemi aperti:** `docs/HANDOFF.md`. **Hardware:** `docs/hardware.md`.

## Stato (10/12/2026)

- Provati sulla penna: menu, tastiera, note col cavo, Wi-Fi e collegamento al worker (`NET`).
- Camera: non funziona ancora. Il flat del modulo arrivato il 10/12 porta i pin in ordine rovesciato (pin 1 del modulo sul 24 del connettore), quindi le alimentazioni del modulo finiscono sui pin sbagliati. La prova col flat tolto ha mostrato che i pin lato scheda sono puliti. Il modulo è stato tolto e non va reinserito. Serve un modulo col flat rovesciato (contatti sull'altra faccia) oppure un connettore con i contatti dall'altro lato: dettagli in `docs/HANDOFF.md`, "Problema 3". Il resto del giro funziona: una foto mandata dal PC al worker riceve la risposta di Gemini in circa 1,5 s.
- Da sistemare sull'hardware: l'accordo dell'antenna (R16/C19), per avere il Wi-Fi a piena potenza.

I segreti (token della penna, password Wi-Fi, chiave Gemini) non stanno nel repo: vedi `firmware/SneakyPen/secrets.h.example`.
