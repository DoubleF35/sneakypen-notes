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

// penne che sanno disegnare le formule (header X-Math: 1, firmware 0.6.0 e dopo)
const SYSTEM_MATH = `Sei l'assistente di SneakyPen, una penna per studenti (anche con DSA) con un display minuscolo: righe da 25 caratteri, 4 alla volta.
Rispondi nella lingua della domanda, in modo diretto e chiaro, con frasi corte. Usa normalmente le lettere accentate (è, à, ù...). Non andare a capo dentro le frasi: il display va a capo da solo.
Solo testo semplice: niente markdown, asterischi, elenchi puntati, tabelle o emoji.
Se la domanda non è di matematica: di solito meno di 300 caratteri, mai oltre 600, e nessuna formula.
Matematica (calcoli, equazioni, espressioni, geometria, fisica con formule): risolvi coi passaggi, fino a circa 900 caratteri.
- Ogni passaggio: una frase corta su una riga (cosa fai), poi la formula da sola sulla riga dopo, tra $$ e $$.
- Le formule in LaTeX semplice: \frac, \sqrt, ^, _, \cdot, \pm, \le, \ge, \ne, \pi, lettere greche, \left( \right).
- Formule corte, al massimo una ventina di simboli: se un passaggio è lungo, spezzalo su più righe $$.
- Niente LaTeX e niente $ dentro le frasi: lì scrivi i numeri e i simboli normali.
- L'ultima formula è il risultato dentro \boxed{}.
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
    const math = req.headers.get("X-Math") === "1";
    if (!question && parts.length === 0) return txt("Domanda vuota", 400);
    parts.push({ text: question || "Spiega quello che c'e' nella foto." });

    let r; const dbg = [];
    for (const model of [env.MODEL || "gemini-3.5-flash-lite", env.FALLBACK_MODEL || "gemini-3.6-flash"]) {
      const t0 = Date.now();
      r = await callGemini(env, model, parts, true, math);
      dbg.push(model + ":" + r.status + ":" + (Date.now() - t0));
      if (r.status === 400) r = await callGemini(env, model, parts, false, math); // modello senza thinkingConfig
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
    const res = txt(math ? cleanMath(out) : clean(out));
    res.headers.set("X-Debug", dbg.join(" "));
    return res;
  },
};

function callGemini(env, model, parts, thinking, math) {
  const generationConfig = { temperature: 0.4, maxOutputTokens: 2048 };
  if (thinking) generationConfig.thinkingConfig = { thinkingLevel: "minimal" };
  return fetch(`https://generativelanguage.googleapis.com/v1beta/models/${model}:generateContent`, {
    method: "POST",
    headers: { "Content-Type": "application/json", "x-goog-api-key": (env.GEMINI_API_KEY || "").trim() },
    body: JSON.stringify({
      systemInstruction: { parts: [{ text: math ? SYSTEM_MATH : SYSTEM }] },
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

// risposta per le penne con le formule: ogni formula da sola su una riga "$$...$$" (la penna la disegna),
// il resto come clean(). Le formule dentro le frasi ($...$) diventano testo semplice.
function cleanMath(s) {
  s = s
    .replace(/\\\[|\\\]/g, () => "$$")
    .replace(/\\\(|\\\)/g, () => "$")
    .replace(/^[ \t]*\$([^$\n]+)\$[ \t]*$/gm, (m, a) => "$$" + a + "$$");   // riga con solo una formula
  const parts = s.split("$$");
  let out = "";
  parts.forEach((p, i) => {
    if (i % 2 === 0) out += clean(p.replace(/\$([^$\n]+)\$/g, (m, a) => texPlain(a)).replace(/[^\x00-\xFF€]/gu, (ch) => UNI_TXT[ch] ?? ch));
    else {
      const f = mathNorm(p);
      if (f) out += "\n$$" + f + "$$\n";
    }
  });
  return out
    .replace(/[ \t]*\n[ \t]*/g, "\n")
    .replace(/\$\$\n{2,}/g, () => "$$\n")   // niente righe vuote dopo le formule
    .replace(/\n{3,}/g, "\n\n")
    .trim();
}

// simboli Unicode che Gemini a volte mette nelle formule -> comandi che la penna sa disegnare
const UNI_TEX = {
  "π": "\\pi ", "≤": "\\le ", "≥": "\\ge ", "≠": "\\ne ", "≈": "\\approx ", "∞": "\\infty ", "→": "\\to ",
  "⇒": "\\Rightarrow ", "−": "-", "–": "-", "√": "\\sqrt ", "α": "\\alpha ", "β": "\\beta ", "γ": "\\gamma ",
  "δ": "\\delta ", "Δ": "\\Delta ", "θ": "\\theta ", "λ": "\\lambda ", "μ": "\\mu ", "σ": "\\sigma ", "Σ": "\\Sigma ",
  "φ": "\\phi ", "ω": "\\omega ", "Ω": "\\Omega ", "∫": "\\int ", "∂": "\\partial ", "∈": "\\in ", "·": "\\cdot ",
  "×": "\\times ", "÷": "\\div ", "±": "\\pm ", "°": "^\\circ ",
};
// gli stessi simboli nelle frasi: il font del testo ha solo il Latin-1
const UNI_TXT = {
  "π": "pi", "≤": "<=", "≥": ">=", "≠": "!=", "≈": "~", "∞": "inf", "→": "->", "⇒": "=>", "−": "-", "√": "sqrt",
  "α": "alfa", "β": "beta", "γ": "gamma", "δ": "delta", "Δ": "Delta", "θ": "theta", "λ": "lambda", "μ": "µ",
  "σ": "sigma", "Σ": "Sigma", "φ": "phi", "ω": "omega", "Ω": "Omega", "∈": "in",
};
function mathNorm(t) {
  return t
    .replace(/[^\x00-\x7F]/gu, (ch) => UNI_TEX[ch] ?? (/[\u00A0-\u00FF]/.test(ch) ? ch : ""))
    .replace(/\\(displaystyle|textstyle)/g, "")
    .replace(/\s+/g, " ")
    .trim();
}

// formula dentro una frase -> testo semplice (x^2 -> x², \frac{a}{b} -> a/b ...)
function texPlain(t) {
  const wrap = (a) => (/^[\w.]+$/.test(a) ? a : "(" + a + ")");
  let s = t;
  for (let k = 0; k < 3; k++) s = s.replace(/\\[dt]?frac\{([^{}]*)\}\{([^{}]*)\}/g, (m, a, b) => wrap(a) + "/" + wrap(b));
  return s
    .replace(/\\sqrt\{([^{}]*)\}/g, "sqrt($1)")
    .replace(/\\(left|right)/g, "")
    .replace(/\^\{?2\}?(?!\d)/g, "²")
    .replace(/\^\{?3\}?(?!\d)/g, "³")
    .replace(/\\cdot/g, "·").replace(/\\times/g, "x").replace(/\\div/g, ":").replace(/\\pm/g, "±")
    .replace(/\\(le|leq)\b/g, "<=").replace(/\\(ge|geq)\b/g, ">=").replace(/\\(ne|neq)\b/g, "!=")
    .replace(/\\approx/g, "~").replace(/\\pi\b/g, "pi").replace(/\\infty/g, "inf")
    .replace(/\^\\circ|\\circ|\\degree/g, "°").replace(/\\(to|rightarrow)\b/g, "->").replace(/\\(Rightarrow|implies)\b/g, "=>")
    .replace(/\\(text|mathrm|textbf|mathbf|operatorname)\{([^{}]*)\}/g, "$2")
    .replace(/\\[,;:! ]/g, " ")
    .replace(/\\([a-zA-Z]+)/g, "$1")
    .replace(/[{}]/g, "");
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