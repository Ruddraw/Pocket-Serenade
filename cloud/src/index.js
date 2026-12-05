// Pikobot voice-note relay. A note disappears 24h after the bot first plays it (unplayed: 30-day cap).
// Storage layout in KV (keys expire after KEEP; liveIndex does the 24h-after-heard filtering):
//   "index"   -> JSON [{id, t, song?, anim?}]  list of notes; only uploads write it, so the bot's polling costs reads, never lists
//                song entries have no audio: the bot plays the melody itself; optional text (<=280 chars) shows after it
//   "n:<id>"  -> WAV bytes (16 kHz, 16-bit, mono)
//   "b:<id>"  -> 8-bit buzzer-tuned copy (pitch x1.3, boosted), made on the sender's phone so the bot just plays it
//   "h:<id>"  -> ms timestamp of the first play (separate key so "heard" never races an upload on the index)
import page from "./page.html";

const DAY = 86400, KEEP = 30 * DAY;
const MAX_NOTES = 40; // every waiting note costs ~1,440 KV reads/day (the bot polls each minute); free plan allows 100k
const MAX_BYTES = 44 + 16000 * 2 * 61; // 60 s of 16 kHz 16-bit mono + header + 1 s slack

export default {
  async fetch(req, env) {
    if (env.CLOSED_MESSAGE) return closedPage(env.CLOSED_MESSAGE); // owner paused the site: every route shows this, nothing is stored
    const url = new URL(req.url);
    const path = url.pathname;

    if (path === "/" && req.method === "GET")
      return new Response(page.replaceAll("{{TO}}", env.TO_NAME || "me"), { headers: { "content-type": "text/html; charset=utf-8" } });

    if (url.searchParams.get("k") !== env.KEY) return new Response("forbidden", { status: 403 });

    if (path === "/notes" && req.method === "GET") {
      const now = Date.now();
      return Response.json((await liveIndex(env)).map(({ h, ...n }) => ({ ...n, age: Math.floor((now - n.t) / 1000), heard: !!h })));
    }

    if (path === "/notes" && req.method === "POST") {
      if (Number(req.headers.get("content-length") || 0) > MAX_BYTES) return new Response("too long", { status: 413 });
      const wav = await req.arrayBuffer();
      if (wav.byteLength > MAX_BYTES || wav.byteLength < 44) return new Response("bad size", { status: 400 });
      const h = new DataView(wav);
      if (h.getUint32(0) !== 0x52494646 || h.getUint32(8) !== 0x57415645) return new Response("not wav", { status: 400 }); // "RIFF" "WAVE"
      const id = Date.now().toString(36) + Math.random().toString(36).slice(2, 6);
      await env.NOTES.put("n:" + id, wav, { expirationTtl: KEEP });
      // shortcut: two uploads within ~1s can drop one from the index (KV has no transactions); fine for one sender
      const notes = await liveIndex(env);
      if (notes.length >= MAX_NOTES) { await env.NOTES.delete("n:" + id); return new Response("inbox full", { status: 429 }); }
      notes.push({ id, t: Date.now() });
      await saveIndex(env, notes);
      return Response.json({ id });
    }

    if (path === "/songs" && req.method === "POST") {
      const { song, anim, text = "" } = await req.json().catch(() => ({}));
      if (![song, anim].every((v) => Number.isInteger(v) && v >= 0 && v < 32)) return new Response("bad song", { status: 400 });
      if (typeof text !== "string" || text.length > 280) return new Response("bad text", { status: 400 });
      const id = Date.now().toString(36) + Math.random().toString(36).slice(2, 6);
      const notes = await liveIndex(env);
      if (notes.length >= MAX_NOTES) return new Response("inbox full", { status: 429 });
      notes.push({ id, t: Date.now(), song, anim, ...(text.trim() && { text: text.trim() }) });
      await saveIndex(env, notes);
      return Response.json({ id });
    }

    const m = path.match(/^\/notes\/([a-z0-9]+)(\/heard|\/buzz)?$/);
    if (m && !m[2] && req.method === "GET") {
      const wav = await env.NOTES.get("n:" + m[1], "stream");
      return wav ? new Response(wav, { headers: { "content-type": "audio/wav" } }) : new Response("gone", { status: 404 });
    }
    if (m && m[2] === "/buzz" && req.method === "GET") {
      const b = await env.NOTES.get("b:" + m[1], "stream");
      return b ? new Response(b, { headers: { "content-type": "application/octet-stream" } }) : new Response("gone", { status: 404 });
    }
    if (m && m[2] === "/buzz" && req.method === "POST") {
      const b = await req.arrayBuffer();
      if (b.byteLength > 16000 * 61 || b.byteLength === 0) return new Response("bad size", { status: 400 });
      await env.NOTES.put("b:" + m[1], b, { expirationTtl: KEEP });
      return new Response("ok");
    }
    if (m && m[2] === "/heard" && req.method === "POST") {
      if (!(await env.NOTES.get("h:" + m[1]))) await env.NOTES.put("h:" + m[1], String(Date.now()), { expirationTtl: KEEP }); // replays don't restart the clock
      return new Response("ok");
    }

    return new Response("not found", { status: 404 });
  },
};

// Notes still alive, each with h = first-play time (0 = unplayed). Old "1" heard markers count as long expired.
async function liveIndex(env) {
  const now = Date.now();
  const notes = ((await env.NOTES.get("index", "json")) || []).filter((n) => n.t > now - KEEP * 1000);
  const heard = await Promise.all(notes.map((n) => env.NOTES.get("h:" + n.id)));
  return notes.map((n, i) => ({ ...n, h: Number(heard[i]) || 0 })).filter((n) => !n.h || n.h > now - DAY * 1000);
}

async function saveIndex(env, notes) {
  await env.NOTES.put("index", JSON.stringify(notes.map(({ h, ...n }) => n)), { expirationTtl: KEEP });
}

function closedPage(msg) {
  const safe = msg.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
  return new Response(
    `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Pocket Serenade</title>` +
      `<style>:root{color-scheme:light dark}body{margin:0;min-height:100vh;display:grid;place-items:center;font:18px/1.5 system-ui,sans-serif}p{max-width:440px;padding:32px 16px;text-align:center}</style><p>${safe}</p>`,
    { status: 410, headers: { "content-type": "text/html; charset=utf-8" } },
  );
}
