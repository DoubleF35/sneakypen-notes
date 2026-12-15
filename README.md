# SneakyPen

Firmware, server e pagina note della SneakyPen, la penna AI con ESP32-S3: display OLED 128x32, un tasto per muoversi (clic avanti, doppio clic OK, pressione lunga indietro), IMU e una camera OV2640 per fotografare il foglio.

## Cosa fa

- **Chiedi a Gemini:** scrivi la domanda con la tastiera sul display e la risposta arriva sul display. Per la matematica la risposta ha i passaggi e le formule disegnate sul display (frazioni, radici, esponenti, lettere greche), anche nelle foto di un esercizio.
- **Foto a Gemini:** inquadri il foglio col mirino sul display, scatti e Gemini risponde a quello che vede (risolve l'esercizio, spiega il testo). Non c'è nessuna domanda da scrivere.
- **Comandi:** nei menu e nelle liste si usa il tasto: clic = voce dopo (dall'ultima si torna alla prima), doppio clic veloce = OK, pressione lunga = indietro. Per scrivere, nella tastiera ci si muove inclinando la penna: clic = scrive il tasto, lungo = indietro.
- **Note:** salvate sulla penna. Si mettono anche dalla pagina web, col cavo USB o via Wi-Fi.
- **Wi-Fi:** fino a 4 reti salvate. Per un problema dell'antenna la potenza è limitata a 5 dBm, quindi la portata è ridotta.

## Dove sta cosa

- **Firmware:** `firmware/SneakyPen/` (v0.6.0). Si compila con arduino-cli e core esp32 3.3.7; i comandi sono in `docs/HANDOFF.md`.
- **Pagina note:** https://federicofassio.it/sneakypen-notes/ (`index.html`). Funziona col cavo USB (Chrome/Edge, Web Serial) o via Wi-Fi (sulla penna: *Note → Scarica dal web*).
- **Worker Cloudflare:** `worker/` (domande e foto a Gemini, note in arrivo dalla pagina).
- **Stato, prove e problemi aperti:** `docs/HANDOFF.md`. **Hardware:** `docs/hardware.md`.

## Stato (15/12/2026)

- Comandi col tasto (15/12): provati a mano sulla penna con la 0.5.0, il doppio clic va bene; con la 0.5.1 la tastiera è di nuovo con l'inclinazione.
- Formule (v0.6.0, 15/12): il worker risponde coi passaggi e il disegno delle formule è provato sulla penna col comando seriale `TEX`; manca la prova a mano di una domanda di matematica dal menu.
- Provati sulla penna (con l'inclinazione, fino alla 0.4.2): menu, tastiera, note col cavo, Wi-Fi e collegamento al worker (`NET`).
- Camera: funziona (15/12) con il flat girato nel verso giusto: `CAM` risponde `camera ok, PID 0x26`, la foto 1600x1200 esce bene e "foto → Wi-Fi → Gemini" va in circa 19 s (foto 1,1 s, Wi-Fi 4,4 s, invio di 220 KB e risposta 13 s), senza brownout. Il flat originale arriva con i pin rovesciati: serve un adattatore che li rigiri (dettagli in `docs/HANDOFF.md`, "Problema 3").
- Da sistemare sull'hardware: l'accordo dell'antenna (R16/C19), per avere il Wi-Fi a piena potenza.

I segreti (token della penna, password Wi-Fi, chiave Gemini) non stanno nel repo: vedi `firmware/SneakyPen/secrets.h.example`.
