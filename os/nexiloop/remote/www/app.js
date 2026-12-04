// nexiloop Remote's page: pairing, the screen and the controls. The pairing code stays in this
// tab's sessionStorage and is sent only to the desktop that served this page.
"use strict";
const $ = (id) => document.getElementById(id);
const store = {
  get() { try { return sessionStorage.getItem("pair") || ""; } catch { return ""; } },
  set(v) { try { v ? sessionStorage.setItem("pair", v) : sessionStorage.removeItem("pair"); } catch {} },
};
let token = store.get();
let rightClick = false;
let lastTap = { x: 0, y: 0, at: 0 };

const fromHash = new URLSearchParams(location.hash.slice(1)).get("pair");
if (fromHash) { token = fromHash; store.set(token); history.replaceState(null, "", location.pathname); }

async function api(action, body = {}) {
  const r = await fetch("/api/" + action, {
    method: "POST", headers: { "Authorization": "Bearer " + token, "Content-Type": "application/json" },
    body: JSON.stringify(body), cache: "no-store",
  });
  const data = await r.json().catch(() => ({}));
  if (r.status === 401) { unpair("The pairing code was not accepted."); throw new Error("unpaired"); }
  if (!r.ok) throw new Error(data.error || r.statusText);
  return data;
}

function say(text) { $("status").textContent = text; }

async function refresh() {
  try {
    const shot = await api("screenshot");
    if (shot.image) $("screen").src = shot.image;
    say("");
  } catch (e) { if (e.message !== "unpaired") say(e.message); }
}

async function act(action, body) {
  try { await api(action, body); setTimeout(refresh, 350); }
  catch (e) { if (e.message !== "unpaired") say(e.message); }
}

function point(ev) {
  const img = $("screen"), r = img.getBoundingClientRect();
  return { x: Math.round((ev.clientX - r.left) * img.naturalWidth / r.width),
           y: Math.round((ev.clientY - r.top) * img.naturalHeight / r.height) };
}

function show(paired) { $("pair").hidden = paired; $("remote").hidden = !paired; }

function unpair(message) { token = ""; store.set(""); show(false); $("pair-error").textContent = message || ""; }

async function pair() {
  try { await api("ping"); show(true); say("Waiting for the person at the desktop to allow control…"); refresh(); }
  catch (e) { if (e.message !== "unpaired") $("pair-error").textContent = e.message; }
}

$("pair-go").onclick = () => { token = $("code").value.trim(); store.set(token); pair(); };
$("screen").addEventListener("pointerup", (ev) => {
  if (!$("screen").naturalWidth) return;
  const p = point(ev), now = Date.now();
  const double = now - lastTap.at < 350 && Math.hypot(p.x - lastTap.x, p.y - lastTap.y) < 24;
  lastTap = { ...p, at: now };
  act("click", { ...p, button: rightClick ? "right" : "left", count: double ? 2 : 1 });
  if (rightClick) { rightClick = false; $("right").setAttribute("aria-pressed", "false"); }
});
$("send").onclick = () => { const t = $("text").value; if (t) { act("type", { text: t }); $("text").value = ""; } };
$("text").addEventListener("keydown", (e) => { if (e.key === "Enter") $("send").onclick(); });
document.querySelectorAll("[data-keys]").forEach((b) => b.onclick = () => act("keys", { keys: b.dataset.keys }));
$("right").onclick = () => { rightClick = !rightClick; $("right").setAttribute("aria-pressed", String(rightClick)); };
const centre = () => ({ x: Math.round(($("screen").naturalWidth || 2) / 2), y: Math.round(($("screen").naturalHeight || 2) / 2) });
$("up").onclick = () => act("scroll", { ...centre(), vertical: -3 });
$("down").onclick = () => act("scroll", { ...centre(), vertical: 3 });
$("refresh").onclick = refresh;
$("unpair").onclick = () => unpair("");
document.addEventListener("visibilitychange", () => { if (!document.hidden && token) refresh(); });
setInterval(() => { if (token && !document.hidden && !$("remote").hidden) refresh(); }, 4000);
if ("serviceWorker" in navigator) navigator.serviceWorker.register("/sw.js").catch(() => {});
if (token) pair(); else show(false);
