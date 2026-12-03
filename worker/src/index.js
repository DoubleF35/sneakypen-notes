// SneakyPen AI worker
// POST /ask  header X-Pen-Token
//   - text/plain: la domanda
//   - image/jpeg: la foto, domanda nell'header X-Question (URL-encoded)
// Risponde text/plain UTF-8, gia' pulito per il display della penna.

const SYSTEM = `Sei l'assistente di SneakyPen, una penna per studenti (anche con DSA) con un display minuscolo: 4 righe da 21 caratteri.
Rispondi nella lingua della domanda, in modo diretto e chiaro, con frasi corte. Usa normalmente le lettere accentate (è, à, ù...). Non andare a capo dentro le frasi: il display va a capo da solo.
Lunghezza: di solito meno di 300 caratteri, mai oltre 600.
Solo testo semplice: niente markdown, asterischi, elenchi puntati, tabelle, emoji o LaTeX.
Per la matematica usa caratteri normali (x^2, sqrt(2), *, /, pi).
Se c'è una foto di un foglio, leggila e rispondi alla domanda; se la domanda e' vuota, spiega o risolvi quello che c'e' nel foglio.`;

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    if (req.method === "OPTIONS") return cors(new Response(null, { status: 204 }));
    if (url.pathname === "/inbox") return cors(await inbox(req, env, url));
    if (req.method === "GET" && url.pathname === "/") return txt("SneakyPen AI ok");
    if (req.method !== "POST" || url.pathname !== "/ask") return txt("Non trovato", 404);
    const token = (env.PEN_TOKEN || "").trim();
    if (!token || (req.headers.get("X-Pen-Token") || "").trim() !== token) return txt("Token non valido", 401);

    const ct = (req.headers.get("Content-Type") || "").toLowerCase();
    let question = "";
    const parts = [];
    try {
      if (ct.startsWith("image/jpeg")) {
        question = decodeURIComponent(req.headers.get("X-Question") || "");
        const buf = await req.arrayBuffer();
        if (buf.byteLength > 4_000_000) return txt("Foto troppo grande", 413);
        parts.push({ inlineData: { mimeType: "image/jpeg", data: toBase64(buf) } });
      } else {
        question = await req.text();
      }
    } catch {
      return txt("Richiesta non valida", 400);
    }
    question = question.trim().slice(0, 1000);
    if (!question && parts.length === 0) return txt("Domanda vuota", 400);
    parts.push({ text: question || "Spiega quello che c'e' nella foto." });

    let r; const dbg = [];
    for (const model of [env.MODEL || "gemini-3.5-flash-lite", env.FALLBACK_MODEL || "gemini-3.6-flash"]) {
      const t0 = Date.now();
      r = await callGemini(env, model, parts, true);
      dbg.push(model + ":" + r.status + ":" + (Date.now() - t0));
      if (r.status === 400) r = await callGemini(env, model, parts, false); // modello senza thinkingConfig
      if (r.ok) break;
      console.log(model, r.status);
    }
    if (!r.ok) {
      const err = await r.text();
      console.log("Gemini", r.status, err.slice(0, 500));
      return txt(r.status === 429 ? "Troppe domande, riprova tra poco" : "Errore Gemini " + r.status, 502);
    }
    const data = await r.json();
    const out = (data.candidates?.[0]?.content?.parts || [])
      .filter((p) => p.text && !p.thought)
      .map((p) => p.text)
      .join("");
    if (!out) return txt("Nessuna risposta", 502);
    const res = txt(clean(out));
    res.headers.set("X-Debug", dbg.join(" "));
    return res;
  },
};

function callGemini(env, model, parts, thinking) {
  const generationConfig = { temperature: 0.4, maxOutputTokens: 2048 };
  if (thinking) generationConfig.thinkingConfig = { thinkingLevel: "minimal" };
  return fetch(`https://generativelanguage.googleapis.com/v1beta/models/${model}:generateContent`, {
    method: "POST",
    headers: { "Content-Type": "application/json", "x-goog-api-key": (env.GEMINI_API_KEY || "").trim() },
    body: JSON.stringify({
      systemInstruction: { parts: [{ text: SYSTEM }] },
      contents: [{ role: "user", parts }],
      generationConfig,
    }),
    signal: AbortSignal.timeout(15000),
  }).catch((e) => new Response(String(e), { status: 504 }));
}

// testo adatto al display: niente markdown, virgolette tipografiche, emoji
function clean(s) {
  return s
    .replace(/\*\*|__|`+|^#+\s*/gm, "")
    .replace(/^\s*[-*•]\s+/gm, "- ")
    .replace(/\$+/g, "")
    .replace(/[‘’‚]/g, "'")
    .replace(/[“”„]/g, '"')
    .replace(/[–—]/g, "-")
    .replace(/…/g, "...")
    .replace(/ /g, " ")
    .replace(/×/g, "x")
    .replace(/[^\n\x20-\x7E -ÿ€]/gu, "")
    .replace(/[ \t]+/g, " ")
    .replace(/\n{3,}/g, "\n\n")
    .trim();
}

function toBase64(buf) {
  const b = new Uint8Array(buf);
  let s = "";
  for (let i = 0; i < b.length; i += 0x8000) s += String.fromCharCode.apply(null, b.subarray(i, i + 0x8000));
  return btoa(s);
}

function txt(s, status = 200) {
  return new Response(s, { status, headers: { "Content-Type": "text/plain; charset=utf-8" } });
}

// ---------------------------------------------------------------- note dalla pagina web
// POST /inbox (testo) aggiunge una nota in attesa; GET /inbox le consegna alla penna e svuota.
// GET /inbox?peek=1 le mostra senza svuotare (per la pagina).
async function inbox(req, env, url) {
  const token = (env.PEN_TOKEN || "").trim();
  if (!token || (req.headers.get("X-Pen-Token") || "").trim() !== token) return txt("Token non valido", 401);
  const list = JSON.parse((await env.NOTES.get("inbox")) || "[]");
  if (req.method === "POST") {
    const t = (await req.text()).replace(/\s+/g, " ").trim().slice(0, 400);
    if (!t) return txt("Nota vuota", 400);
    if (list.length >= 50) return txt("Troppe note in attesa", 429);
    list.push(t);
    await env.NOTES.put("inbox", JSON.stringify(list));
    return txt("OK " + list.length);
  }
  if (req.method === "DELETE") {
    await env.NOTES.delete("inbox");
    return txt("OK");
  }
  if (req.method === "GET") {
    if (!url.searchParams.get("peek") && list.length) await env.NOTES.delete("inbox");
    return txt(list.join("\n"));
  }
  return txt("Metodo non valido", 405);
}

function cors(res) {
  const h = new Headers(res.headers);
  h.set("Access-Control-Allow-Origin", "*");
  h.set("Access-Control-Allow-Headers", "Content-Type, X-Pen-Token");
  h.set("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
  return new Response(res.body, { status: res.status, headers: h });
}