#!/usr/bin/env python3
"""The map generator in the browser: a local page to set every parameter, see the estimate, generate with
progress and cancel, and look at the result. Standard library and Pillow only.

    python -E tools/mapgen_ui.py [--port 8765] [--no-browser]

Serves on 127.0.0.1 only (requests naming another host are refused). One generation at a time, in a
background thread; the page polls its progress. Settings: tools/mapgen/config.py; MODDING.md, "Map generator".
"""
import argparse
import io
import json
import os
import sys
import threading
import traceback
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mapgen import config, pipeline  # noqa: E402

from PIL import Image, ImageFilter  # noqa: E402


class Job:
    """The one generation that may run; its progress lines, result and images."""

    def __init__(self):
        self.lock = threading.Lock()
        self.state = "idle"            # idle, running, done, failed, cancelled
        self.lines = []
        self.summary = None
        self.error = None
        self.cancel = False
        self.images = {}               # name -> PNG bytes
        self.serial = 0

    def start(self, settings):
        with self.lock:
            if self.state == "running":
                return False
            self.state, self.lines, self.summary, self.error = "running", [], None, None
            self.cancel, self.images = False, {}
            self.serial += 1
        threading.Thread(target=self.work, args=(settings,), daemon=True).start()
        return True

    def log(self, text):
        with self.lock:
            self.lines.append(text)

    def work(self, settings):
        try:
            summary = pipeline.run(settings, progress=self.log, cancel=lambda: self.cancel, keep_preview=True)
            images = {}
            pol = summary.pop("_political", None)
            if pol is not None:
                images["political"] = png(pol)
            images.update(previews(summary["out"]))
            with self.lock:
                self.summary, self.images, self.state = summary, images, "done"
        except pipeline.Cancelled:
            with self.lock:
                self.state = "cancelled"
                self.lines.append("cancelled (a partly written mod folder is replaced by the next generation)")
        except config.SettingsError as e:
            with self.lock:
                self.state, self.error = "failed", str(e)
        except Exception as e:  # shown on the page, with the trace in the log
            with self.lock:
                self.state, self.error = "failed", "%s: %s" % (type(e).__name__, e)
                self.lines.extend(traceback.format_exc().splitlines())

    def status(self, since):
        with self.lock:
            return {"state": self.state, "lines": self.lines[since:], "count": len(self.lines),
                    "summary": self.summary, "error": self.error, "serial": self.serial,
                    "images": sorted(self.images)}


def png(im):
    buf = io.BytesIO()
    im.save(buf, "PNG", optimize=False)
    return buf.getvalue()


def previews(out, width=1600):
    """Small pictures of the written map: provinces, and terrain with rivers and water."""
    m = os.path.join(out, "map")
    res = {}
    prov = Image.open(os.path.join(m, "provinces.bmp")).convert("RGB")
    w, h = prov.size
    size = (width, max(1, round(h * width / w)))
    res["provinces"] = png(prov.resize(size, Image.Resampling.NEAREST))
    terr = Image.open(os.path.join(m, "terrain.bmp")).convert("RGB")
    riv = Image.open(os.path.join(m, "rivers.bmp"))
    mask = riv.point(lambda v: 255 if v <= 11 else 0, "L")
    water = riv.point(lambda v: 255 if v == 254 else 0, "L")
    terr.paste((40, 70, 120), mask=water)
    terr.paste((60, 150, 255), mask=mask.filter(ImageFilter.MaxFilter(3)))
    res["terrain"] = png(terr.resize(size, Image.Resampling.BOX))
    return res


JOB = Job()


def estimate(user):
    try:
        s = config.merge(user)
        config.check(s)
        est = config.estimate(s)
        name = str(s["mod_name"]).strip()
        est["out"] = s["out"] or (os.path.join(config.default_mod_dir(), config.slug(name)) if name else "")
        est["errors"] = [] if name else ["give the mod a name (Output)"]
        out = est["out"]
        est["overwrite"] = bool(out and os.path.isdir(out) and os.listdir(out))
        est["ours"] = bool(out and os.path.isfile(os.path.join(out, pipeline.MARKER)))
        if name and out:
            clash = pipeline.mod_name_clash(os.path.dirname(os.path.abspath(out)), name, out)
            if clash:
                est["errors"].append("mod name %r is already used by %s" % (name, ", ".join(clash)))
        if est["overwrite"] and not est["ours"]:
            est["errors"].append("%s is not empty and was not written by the generator" % out)
        if not os.path.isfile(os.path.join(s["game"], "map", "definition.csv")):
            est["errors"].append("game folder: no map/definition.csv there")
        return est
    except (config.SettingsError, ValueError, TypeError) as e:
        return {"errors": [str(e)]}


class Handler(BaseHTTPRequestHandler):
    server_version = "mapgen_ui"

    def log_message(self, fmt, *args):  # quiet
        pass

    def allowed(self):
        """Only this machine's own page: the Host (and Origin, if sent) must be 127.0.0.1 or localhost."""
        port = self.server.server_address[1]
        ok = {"127.0.0.1:%d" % port, "localhost:%d" % port}
        if self.headers.get("Host", "") not in ok:
            return False
        origin = self.headers.get("Origin")
        return origin is None or origin in {"http://" + h for h in ok}

    def send(self, code, body, ctype="application/json"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode("utf-8")
        elif isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        if n > 1 << 20:
            raise ValueError("request too large")
        data = self.rfile.read(n) if n else b"{}"
        return json.loads(data.decode("utf-8") or "{}")

    def do_GET(self):
        if not self.allowed():
            return self.send(403, {"error": "forbidden"})
        path = self.path.split("?")[0]
        if path == "/":
            return self.send(200, PAGE, "text/html; charset=utf-8")
        if path == "/api/meta":
            return self.send(200, {"defaults": config.DEFAULTS, "params": config.PARAMS,
                                   "mod_dir": config.default_mod_dir()})
        if path == "/api/status":
            since = int((self.path.split("since=") + ["0"])[1].split("&")[0] or 0)
            return self.send(200, JOB.status(since))
        if path.startswith("/api/image/"):
            name = path.rsplit("/", 1)[1].split(".")[0]
            with JOB.lock:
                data = JOB.images.get(name)
            if data is None:
                return self.send(404, {"error": "no image"})
            return self.send(200, data, "image/png")
        return self.send(404, {"error": "not found"})

    def do_POST(self):
        if not self.allowed():
            return self.send(403, {"error": "forbidden"})
        if self.headers.get("Content-Type", "").split(";")[0] != "application/json":
            return self.send(415, {"error": "JSON only"})
        try:
            data = self.body()
        except ValueError as e:
            return self.send(400, {"error": str(e)})
        if self.path == "/api/estimate":
            return self.send(200, estimate(data.get("settings", {})))
        if self.path == "/api/generate":
            est = estimate(data.get("settings", {}))
            if est.get("errors"):
                return self.send(400, {"error": "; ".join(est["errors"])})
            if est.get("overwrite") and not data.get("overwrite"):
                return self.send(409, {"error": "the folder exists: confirm overwriting it"})
            if not JOB.start(data["settings"]):
                return self.send(409, {"error": "a generation is running"})
            return self.send(200, {"ok": True})
        if self.path == "/api/cancel":
            JOB.cancel = True
            return self.send(200, {"ok": True})
        if self.path == "/api/load":
            path = str(data.get("path", "")).strip().strip('"')
            if os.path.isdir(path):
                path = os.path.join(path, pipeline.MARKER)
            try:
                with open(path, encoding="utf-8") as f:
                    s = config.merge(json.load(f))
            except (OSError, ValueError, config.SettingsError) as e:
                return self.send(400, {"error": str(e)})
            return self.send(200, {"settings": s})
        return self.send(404, {"error": "not found"})


PAGE = r"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>HoI4 map generator</title>
<style>
:root { --bg:#16191d; --panel:#1f242a; --line:#323a43; --text:#dde3ea; --dim:#8d99a6; --acc:#d9a441; --bad:#e06c5a; --ok:#7cc46e; }
* { box-sizing:border-box; }
body { margin:0; background:var(--bg); color:var(--text); font:14px/1.45 "Segoe UI", system-ui, sans-serif; }
header { padding:14px 22px; border-bottom:1px solid var(--line); display:flex; gap:16px; align-items:baseline; }
header h1 { font-size:18px; margin:0; letter-spacing:.5px; }
header span { color:var(--dim); }
main { display:grid; grid-template-columns: minmax(380px, 520px) minmax(0, 1fr); gap:18px; padding:18px 22px; }
section { background:var(--panel); border:1px solid var(--line); border-radius:8px; padding:12px 14px; margin-bottom:14px; }
section h2 { font-size:13px; text-transform:uppercase; letter-spacing:1px; color:var(--acc); margin:0 0 8px; }
.row { display:grid; grid-template-columns: 190px 1fr 92px; gap:8px; align-items:center; padding:3px 0; }
.row label { color:var(--text); }
.row .help { grid-column: 1 / 4; color:var(--dim); font-size:12px; margin:-2px 0 4px; display:none; }
.row:hover .help { display:block; }
.row.wide { grid-template-columns: 190px 1fr; }
.row.wide .help { grid-column: 1 / 3; }
input[type=range] { width:100%; accent-color:var(--acc); }
input[type=number], input[type=text] { width:100%; background:#12151a; color:var(--text); border:1px solid var(--line); border-radius:4px; padding:4px 6px; }
input[type=checkbox] { accent-color:var(--acc); width:16px; height:16px; }
button { background:#2b323a; color:var(--text); border:1px solid var(--line); border-radius:5px; padding:6px 12px; cursor:pointer; font:inherit; }
button:hover { border-color:var(--acc); }
button.primary { background:var(--acc); color:#1a1a1a; border-color:var(--acc); font-weight:600; }
button:disabled { opacity:.45; cursor:default; }
.bar { display:flex; gap:8px; flex-wrap:wrap; align-items:center; }
.est { display:grid; grid-template-columns: max-content minmax(0, 1fr); gap:2px 14px; }
.est div:nth-child(odd) { color:var(--dim); }
.msg { margin-top:8px; overflow-wrap:anywhere; }
.est div { overflow-wrap:anywhere; }
.msg div { padding:3px 0; }
.err { color:var(--bad); } .warn { color:var(--acc); } .good { color:var(--ok); }
pre#log { background:#0f1215; border:1px solid var(--line); border-radius:6px; padding:8px; height:220px; overflow:auto; margin:8px 0 0; font:12px/1.4 Consolas, monospace; color:#b9c3cd; }
.tabs { display:flex; gap:6px; margin-bottom:8px; }
.tabs button.on { border-color:var(--acc); color:var(--acc); }
#preview img { width:100%; border:1px solid var(--line); border-radius:4px; image-rendering:pixelated; background:#0f1215; }
#summary { display:grid; grid-template-columns: repeat(auto-fill, minmax(160px, 1fr)); gap:6px 14px; margin-top:8px; }
#summary div span { color:var(--dim); display:block; font-size:12px; }
.progress { height:4px; background:#0f1215; border-radius:2px; overflow:hidden; margin-top:8px; }
.progress div { height:100%; width:0; background:var(--acc); transition:width .3s; }
</style></head>
<body>
<header><h1>HoI4 map generator</h1><span>one random world as a map mod &middot; runs on this computer only</span></header>
<main>
<div id="form"></div>
<div>
  <section>
    <h2>Estimate</h2>
    <div class="help" id="src" style="margin-bottom:8px"></div>
    <div class="est" id="est"></div>
    <div class="msg" id="estmsg"></div>
  </section>
  <section>
    <h2>Generate</h2>
    <div class="bar">
      <button class="primary" id="go">Generate</button>
      <button id="cancel" disabled>Cancel</button>
      <span id="state" style="color:var(--dim)">idle</span>
    </div>
    <div class="progress"><div id="pbar"></div></div>
    <pre id="log"></pre>
    <div id="summary"></div>
    <div class="msg" id="valmsg"></div>
  </section>
  <section id="previewbox" style="display:none">
    <h2>Preview</h2>
    <div class="tabs" id="tabs"></div>
    <div id="preview"></div>
  </section>
  <section>
    <h2>Settings</h2>
    <div class="bar">
      <button id="save">Save settings…</button>
      <label class="bar"><button id="openbtn">Load file…</button><input type="file" id="file" accept=".json" style="display:none"></label>
      <input type="text" id="loadpath" placeholder="or a generated mod's folder" style="flex:1; min-width:180px">
      <button id="loadgo">Load</button>
      <button id="reset">Defaults</button>
    </div>
    <div class="msg" id="setmsg"></div>
  </section>
</div>
</main>
<script>
let META = null, S = null, since = 0, timer = null, estTimer = null, serial = 0;
const $ = id => document.getElementById(id);
const fmt = n => typeof n === "number" ? n.toLocaleString("en-US") : n;
const esc = t => String(t).replace(/[&<>"]/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]));

async function api(path, body) {
  const r = await fetch(path, body === undefined ? {} : {method:"POST", headers:{"Content-Type":"application/json"}, body:JSON.stringify(body)});
  const j = await r.json().catch(() => ({}));
  if (!r.ok) throw Object.assign(new Error(j.error || r.statusText), {status:r.status});
  return j;
}

function control(p) {
  const [group, key, label, kind, min, max, step, help] = p;
  const row = document.createElement("div");
  row.className = "row" + (["text","path","date","bool"].includes(kind) ? " wide" : "");
  row.dataset.key = key;
  const id = "f_" + key;
  if (kind === "terrain") {
    row.className = "";
    for (const t of Object.keys(META.defaults.terrain)) row.appendChild(slider(t[0].toUpperCase() + t.slice(1), "t_" + t, min, max, step, () => S.terrain[t], v => S.terrain[t] = v, "int"));
    const h = document.createElement("div"); h.style.color = "var(--dim)"; h.style.fontSize = "12px"; h.textContent = help; row.appendChild(h);
    return row;
  }
  if (kind === "int" || kind === "float") return slider(label, id, min, max, step, () => S[key], v => S[key] = v, kind, help, key);
  const lab = document.createElement("label"); lab.textContent = label; lab.htmlFor = id; row.appendChild(lab);
  const inp = document.createElement("input"); inp.id = id;
  if (kind === "bool") { inp.type = "checkbox"; inp.checked = !!S[key]; inp.onchange = () => { S[key] = inp.checked; changed(); }; row.appendChild(inp); }
  else {
    inp.type = "text"; inp.value = S[key] || "";
    if (key === "out") inp.placeholder = "(automatic)";
    inp.oninput = () => { S[key] = inp.value; changed(); };
    if (key === "seed") {}
    row.appendChild(inp);
  }
  const h = document.createElement("div"); h.className = "help"; h.textContent = help; row.appendChild(h);
  return row;
}

function slider(label, id, min, max, step, get, set, kind, help, key) {
  const row = document.createElement("div"); row.className = "row";
  const lab = document.createElement("label"); lab.textContent = label; lab.htmlFor = id; row.appendChild(lab);
  if (key) row.dataset.key = key;
  const r = document.createElement("input"); r.type = "range"; r.min = min; r.max = Math.min(max, kind === "int" && max > 100000 ? 400000 : max); r.step = step;
  const n = document.createElement("input"); n.type = "number"; n.id = id; n.min = min; n.max = max; n.step = step;
  const sync = v => { r.value = v; n.value = v; };
  sync(get());
  const put = v => { v = kind === "int" ? Math.round(+v) : +v; if (isNaN(v)) return; set(v); sync(v); changed(); };
  r.oninput = () => put(r.value); n.onchange = () => put(n.value);
  row.appendChild(r); row.appendChild(n);
  if (key === "seed") {
    r.style.display = "none";
    const b = document.createElement("button"); b.textContent = "Random"; b.onclick = () => put(Math.floor(Math.random() * 2147483647));
    row.insertBefore(b, n);
  }
  if (help) { const h = document.createElement("div"); h.className = "help"; h.textContent = help; row.appendChild(h); }
  return row;
}

function buildForm() {
  const f = $("form"); f.innerHTML = "";
  const groups = {};
  for (const p of META.params) {
    if (!groups[p[0]]) { const s = document.createElement("section"); s.innerHTML = "<h2>" + esc(p[0]) + "</h2>"; f.appendChild(s); groups[p[0]] = s; }
    groups[p[0]].appendChild(control(p));
  }
}

// Settings an imported (Azgaar) map does not use: dimmed while one is given.
const IMPORT_UNUSED = ["land_share", "aspect", "continents", "continent_size_variation", "islands", "lakes",
                       "polar_ocean", "seam_ocean", "terrain", "countries", "country_size_variation"];
function dimUnused() {
  const on = String(S.azgaar || "").trim() !== "";
  for (const k of IMPORT_UNUSED) for (const el of document.querySelectorAll('[data-key="' + k + '"]')) {
    el.style.opacity = on ? "0.4" : ""; el.title = on ? "Not used: the Azgaar map gives this" : "";
  }
}

function changed() { dimUnused(); clearTimeout(estTimer); estTimer = setTimeout(runEstimate, 250); }

async function runEstimate() {
  const e = await api("/api/estimate", {settings:S}).catch(err => ({errors:[err.message]}));
  const rows = [];
  $("src").textContent = e.source ? "Source: " + e.source : "";
  if (e.width) {
    rows.push(["Map", fmt(e.width) + " × " + fmt(e.height) + " px"]);
    rows.push(["Land provinces", "≈ " + fmt(e.land_provinces) + " (" + e.land_province_px + " px)"]);
    rows.push(["Sea provinces", "≈ " + fmt(e.sea_provinces) + " (" + e.sea_province_px + " px)"]);
    rows.push(["Sea nodes", "≈ " + fmt(e.sea_nodes) + " (naval table " + (e.naval_table_bytes / 1e6).toFixed(1) + " MB)"]);
    rows.push(["Map buffer", (e.map_scratch_bytes / 1048576).toFixed(1) + " MiB (vanilla limit 50)"]);
    rows.push(["Mod folder", esc(e.out || "–")]);
  }
  $("est").innerHTML = rows.map(r => "<div>" + r[0] + "</div><div>" + r[1] + "</div>").join("");
  const m = [];
  for (const x of e.errors || []) m.push('<div class="err">✖ ' + esc(x) + "</div>");
  for (const x of e.warnings || []) m.push('<div class="warn">▲ ' + esc(x) + "</div>");
  for (const x of e.loader || []) m.push('<div class="warn">needs the loader: ' + esc(x) + "</div>");
  if (e.overwrite && e.ours) m.push('<div class="warn">the folder holds an earlier generated map: generating replaces it</div>');
  if (!m.length && e.width) m.push('<div class="good">✔ runs on vanilla, no loader needed</div>');
  $("estmsg").innerHTML = m.join("");
  $("go").dataset.overwrite = e.overwrite ? "1" : "";
  $("go").disabled = !!(e.errors && e.errors.length) || $("state").textContent === "running";
}

async function generate() {
  let overwrite = false;
  if ($("go").dataset.overwrite) {
    if (!confirm("Replace the map in the existing folder?")) return;
    overwrite = true;
  }
  $("log").textContent = ""; $("summary").innerHTML = ""; $("valmsg").innerHTML = ""; since = 0;
  try { await api("/api/generate", {settings:S, overwrite}); }
  catch (err) { $("valmsg").innerHTML = '<div class="err">' + esc(err.message) + "</div>"; return; }
  poll();
}

const STAGES = ["geography done", "provinces:", "provinces.bmp drawn", "neighbours:", "politics:", "provinces.bmp written",
                "textures: heightmap", "textures: normals", "positions", "map files", "history and countries", "validate: states", "done:"];
async function poll() {
  clearTimeout(timer);
  const st = await api("/api/status?since=" + since).catch(() => null);
  if (!st) { timer = setTimeout(poll, 1000); return; }
  if (st.serial !== serial && since > st.count) since = 0;
  serial = st.serial;
  if (st.lines.length) { $("log").textContent += st.lines.join("\n") + "\n"; $("log").scrollTop = 1e9; }
  since = st.count;
  const all = $("log").textContent;
  let k = 0; STAGES.forEach((s, i) => { if (all.includes(s)) k = i + 1; });
  $("pbar").style.width = (st.state === "done" ? 100 : Math.round(100 * k / STAGES.length)) + "%";
  $("state").textContent = st.state;
  $("cancel").disabled = st.state !== "running";
  $("go").disabled = st.state === "running";
  if (st.state === "running") { timer = setTimeout(poll, 500); return; }
  if (st.state === "failed") $("valmsg").innerHTML = '<div class="err">✖ ' + esc(st.error) + "</div>";
  if (st.state === "done") showResult(st);
  runEstimate();
}

function showResult(st) {
  const s = st.summary;
  const keys = [["provinces","Provinces"],["land","Land"],["sea","Sea"],["lakes","Lakes"],["states","States"],["countries","Countries"],
                ["regions","Strategic regions"],["sea_nodes","Sea nodes"],["straits","Straits"],["impassable","Impassable borders"],["seconds","Seconds"]];
  $("summary").innerHTML = keys.filter(k => s[k[0]] !== undefined).map(k => "<div><span>" + k[1] + "</span>" + fmt(s[k[0]]) + "</div>").join("")
    + "<div><span>Tags</span>" + esc((s.tags || []).slice(0, 12).join(" ")) + ((s.tags || []).length > 12 ? " …" : "") + "</div>";
  const v = s.validation || {errors:[], warnings:[]};
  const m = v.errors.map(x => '<div class="err">✖ ' + esc(x) + "</div>").concat(v.warnings.map(x => '<div class="warn">▲ ' + esc(x) + "</div>"));
  if (!v.errors.length) m.unshift('<div class="good">✔ validated: no errors. Written to ' + esc(s.out) + "</div>");
  $("valmsg").innerHTML = m.join("");
  const tabs = $("tabs"); tabs.innerHTML = "";
  const names = {political:"Countries", terrain:"Terrain & rivers", provinces:"Provinces"};
  st.images.sort((a, b) => Object.keys(names).indexOf(a) - Object.keys(names).indexOf(b));
  for (const im of st.images) {
    const b = document.createElement("button"); b.textContent = names[im] || im;
    b.onclick = () => { [...tabs.children].forEach(c => c.classList.remove("on")); b.classList.add("on");
      $("preview").innerHTML = '<img alt="' + im + '" src="/api/image/' + im + ".png?" + st.serial + '">'; };
    tabs.appendChild(b);
  }
  $("previewbox").style.display = st.images.length ? "" : "none";
  if (tabs.firstChild) tabs.firstChild.click();
}

function download() {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(S, null, 2)], {type:"application/json"}));
  a.download = (S.mod_name || "map").replace(/[^A-Za-z0-9]+/g, "_") + "_settings.json"; a.click();
}

function apply(s, note) { S = s; buildForm(); changed(); $("setmsg").innerHTML = note ? '<div class="good">' + esc(note) + "</div>" : ""; }

async function init() {
  META = await api("/api/meta");
  S = JSON.parse(JSON.stringify(META.defaults));
  S.seed = Math.floor(Math.random() * 2147483647);
  buildForm(); dimUnused(); runEstimate();
  $("go").onclick = generate;
  $("cancel").onclick = () => api("/api/cancel", {});
  $("save").onclick = download;
  $("openbtn").onclick = () => $("file").click();
  $("file").onchange = async () => {
    const f = $("file").files[0]; if (!f) return;
    try { const s = JSON.parse(await f.text()); apply(Object.assign(JSON.parse(JSON.stringify(META.defaults)), s), "loaded " + f.name); }
    catch (err) { $("setmsg").innerHTML = '<div class="err">' + esc(err.message) + "</div>"; }
  };
  $("loadgo").onclick = async () => {
    try { const r = await api("/api/load", {path:$("loadpath").value}); apply(r.settings, "loaded from " + $("loadpath").value); }
    catch (err) { $("setmsg").innerHTML = '<div class="err">' + esc(err.message) + "</div>"; }
  };
  $("reset").onclick = () => apply(JSON.parse(JSON.stringify(META.defaults)), "defaults");
  poll();
}
init();
</script>
</body></html>
"""


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--no-browser", action="store_true")
    args = ap.parse_args()
    httpd = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    url = "http://127.0.0.1:%d/" % args.port
    print("map generator: %s (Ctrl+C stops)" % url, flush=True)
    if not args.no_browser:
        webbrowser.open(url)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        httpd.server_close()


if __name__ == "__main__":
    main()
