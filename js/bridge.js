/* Green Fairy Pro Web Runtime Bridge: On-Demand Hydration + Web MIDI/MPE + Drag-Drop WAV + Morph/Scenes + Tag Browser + WebXR */
(function () {
  const canvas = document.getElementById("canvas");
  const loadingEl = document.getElementById("gf-loading");
  const statusMsg = document.getElementById("gf-status-msg");
  const modeBadge = document.getElementById("gf-mode-badge");
  const presetSelect = document.getElementById("gf-preset-select");
  const mutateBtn = document.getElementById("gf-mutate-btn");
  const melodySelect = document.getElementById("gf-melody-select");
  const recBtn = document.getElementById("gf-rec-btn");
  const loopBtn = document.getElementById("gf-loop-btn");
  const proBtn = document.getElementById("gf-pro-btn");
  const proDrawer = document.getElementById("gf-pro-drawer");
  const audioBtn = document.getElementById("gf-audio-btn");
  const xrBtn = document.getElementById("gf-xr-btn");
  const dropOverlay = document.getElementById("gf-drop-overlay");

  const tapBtn = document.getElementById("gf-tap-btn");
  const nudgeDnBtn = document.getElementById("gf-nudge-dn");
  const nudgeUpBtn = document.getElementById("gf-nudge-up");
  const bpmValEl = document.getElementById("gf-bpm-val");
  const wavRecBtn = document.getElementById("gf-wav-rec-btn");
  const wavDlBtn = document.getElementById("gf-wav-dl-btn");
  const exportLuaBtn = document.getElementById("gf-export-lua-btn");
  const abCmpBtn = document.getElementById("gf-ab-cmp-btn");
  const mpeBtn = document.getElementById("gf-mpe-btn");
  const midiBadge = document.getElementById("gf-midi-badge");
  const wavImportBtn = document.getElementById("gf-wav-import-btn");
  const wavFileInput = document.getElementById("gf-wav-file");
  const storeABtn = document.getElementById("gf-store-a-btn");
  const storeBBtn = document.getElementById("gf-store-b-btn");
  const morphSlider = document.getElementById("gf-morph-ab");
  const morphToggleBtn = document.getElementById("gf-morph-toggle");
  const morphReadout = document.getElementById("gf-morph-readout");
  const sceneSaveModeBtn = document.getElementById("gf-scene-save-mode");
  const sceneGrid = document.getElementById("gf-scene-grid");
  const browserSearch = document.getElementById("gf-browser-search");
  const browserFavsBtn = document.getElementById("gf-browser-favs-btn");
  const browserCountEl = document.getElementById("gf-browser-count");
  const tagBarEl = document.getElementById("gf-tag-bar");
  const browserListEl = document.getElementById("gf-browser-list");
  const citadelListEl = document.getElementById("gf-citadel-list");
  const citadelClearBtn = document.getElementById("gf-citadel-clear");
  const worldSpeedSlider = document.getElementById("gf-world-speed");
  const worldAmpSlider = document.getElementById("gf-world-amp");
  const worldSpeedValEl = document.getElementById("gf-world-speed-val");
  const worldAmpValEl = document.getElementById("gf-world-amp-val");
  const worldMotionResetBtn = document.getElementById("gf-world-motion-reset");

  let ready = false;
  let currentMode = 0; /* 0=desktop, 1=touch, 2=xr */
  let fetchedAssets = [];
  let fetchedSet = new Set();
  let presetCatalog = [];
  let melodyCatalog = [];
  let sceneSaveMode = false;
  let favOnly = false;
  let selectedTags = new Set();
  let favorites = new Set();
  let midiInputsCount = 0;

  try {
    const savedFavs = JSON.parse(localStorage.getItem("gf_favorites_v1") || "[]");
    if (Array.isArray(savedFavs)) savedFavs.forEach((p) => favorites.add(p));
  } catch (_) {}

  function persistFavorites() {
    try { localStorage.setItem("gf_favorites_v1", JSON.stringify(Array.from(favorites))); } catch (_) {}
  }

  function detectInputMode() {
    const params = new URLSearchParams(window.location.search);
    const forced = params.get("mode");
    if (forced === "touch") return 1;
    if (forced === "desktop") return 0;
    const coarse = window.matchMedia && window.matchMedia("(pointer: coarse)").matches;
    const hasTouch = (navigator.maxTouchPoints || 0) > 0 || ("ontouchstart" in window);
    const narrow = window.innerWidth <= 820;
    return (coarse || (hasTouch && narrow) || narrow) ? 1 : 0;
  }

  function modeLabel(m) {
    return m === 2 ? "WEBXR" : (m === 1 ? "TOUCH" : "DESKTOP");
  }

  function syncMode(m) {
    currentMode = m;
    modeBadge.textContent = "MODE: " + modeLabel(m);
    document.body.classList.toggle("gf-touch-mode", m === 1);
    if (ready && Module._gf_platform_set_input_mode) {
      Module._gf_platform_set_input_mode(m);
    }
  }

  function ensureDir(path) {
    const parts = path.split("/").filter(Boolean);
    let cur = "";
    for (let i = 0; i < parts.length; i++) {
      cur += "/" + parts[i];
      try { Module.FS.mkdir(cur); } catch (_) {}
    }
  }

  async function fetchAssetIntoFS(rel) {
    if (fetchedSet.has(rel)) return true;
    const r = await fetch("assets/" + rel, { cache: "no-cache" });
    if (!r.ok) throw new Error("Failed to fetch external asset: " + rel + " (" + r.status + ")");
    const bytes = new Uint8Array(await r.arrayBuffer());
    const full = "/assets/" + rel;
    const slash = full.lastIndexOf("/");
    if (slash > 0) ensureDir(full.slice(0, slash));
    Module.FS.writeFile(full, bytes);
    fetchedSet.add(rel);
    fetchedAssets.push(rel);
    return true;
  }

  function renderPresetBrowser() {
    if (!browserListEl) return;
    const q = (browserSearch ? browserSearch.value : "").trim().toLowerCase();
    const filtered = presetCatalog.filter((p) => {
      if (favOnly && !favorites.has(p.path)) return false;
      const tags = Array.isArray(p.tags) ? p.tags : [];
      for (const tg of selectedTags) {
        if (!tags.includes(tg)) return false;
      }
      if (q) {
        const hitName = (p.name || "").toLowerCase().includes(q);
        const hitRealm = (p.realm || "").toLowerCase().includes(q);
        const hitTag = tags.some((t) => t.toLowerCase().includes(q));
        if (!hitName && !hitRealm && !hitTag) return false;
      }
      return true;
    });

    if (browserCountEl) browserCountEl.textContent = filtered.length + "/" + presetCatalog.length;
    browserListEl.innerHTML = "";
    const slice = filtered.slice(0, 80);
    for (const p of slice) {
      const row = document.createElement("div");
      row.className = "gf-preset-row";

      const nm = document.createElement("span");
      nm.className = "gf-preset-name";
      nm.textContent = p.name;
      nm.title = p.name + " [" + (p.tags || []).join(", ") + "]";
      nm.addEventListener("click", () => { unlockAudio(); loadPresetOnDemand(p.path); });

      const btnA = document.createElement("button");
      btnA.className = "gf-mini-btn";
      btnA.textContent = "A";
      btnA.title = "Load into Morph Slot A";
      btnA.addEventListener("click", async () => {
        unlockAudio();
        if (await loadPresetOnDemand(p.path)) window.GreenFairy.morphStoreA(p.name);
      });

      const btnB = document.createElement("button");
      btnB.className = "gf-mini-btn";
      btnB.textContent = "B";
      btnB.title = "Load into Morph Slot B";
      btnB.addEventListener("click", async () => {
        unlockAudio();
        if (await loadPresetOnDemand(p.path)) window.GreenFairy.morphStoreB(p.name);
      });

      const btnFav = document.createElement("button");
      btnFav.className = "gf-mini-btn" + (favorites.has(p.path) ? " gf-fav" : "");
      btnFav.textContent = favorites.has(p.path) ? "★" : "☆";
      btnFav.addEventListener("click", () => {
        if (favorites.has(p.path)) favorites.delete(p.path);
        else favorites.add(p.path);
        persistFavorites();
        renderPresetBrowser();
      });

      row.appendChild(nm);
      row.appendChild(btnA);
      row.appendChild(btnB);
      row.appendChild(btnFav);
      browserListEl.appendChild(row);
    }
  }

  function buildBrowserTags() {
    if (!tagBarEl) return;
    const featured = ["pad", "choir", "ambient", "cinematic", "granular", "fm", "shimmer", "bass", "lead", "pluck", "drone", "arp", "rhythmic", "modal", "westcoast", "vocal", "harp", "drums", "chaos", "turing", "spectral", "tape"];
    tagBarEl.innerHTML = "";
    for (const tg of featured) {
      const btn = document.createElement("button");
      btn.className = "gf-tag" + (selectedTags.has(tg) ? " gf-on" : "");
      btn.textContent = tg;
      btn.dataset.tag = tg;
      btn.addEventListener("click", () => {
        if (selectedTags.has(tg)) selectedTags.delete(tg);
        else selectedTags.add(tg);
        btn.classList.toggle("gf-on", selectedTags.has(tg));
        renderPresetBrowser();
      });
      tagBarEl.appendChild(btn);
    }
  }

  const CITADEL_WINGS = [
    { key: "resonator",  label: "Modal & Harp (L2/PAV)" },
    { key: "westcoast",  label: "West Coast & Vocal" },
    { key: "percussion", label: "Euclidean Drums & Chaos" },
    { key: "generative", label: "Turing & Dual Maths" },
    { key: "acoustics",  label: "Spectral, Tape & 3D (L3)" },
  ];

  function renderCitadelArchitect() {
    if (!citadelListEl) return;
    let activeMap = {};
    if (ready && window.GreenFairy && window.GreenFairy.proAction) {
      try {
        const raw = window.GreenFairy.proAction("citadel:list");
        const arr = JSON.parse(raw || "[]");
        if (Array.isArray(arr)) {
          for (const it of arr) activeMap[it.wing] = it;
        }
      } catch (_) {}
    }
    citadelListEl.innerHTML = "";
    for (const w of CITADEL_WINGS) {
      const info = activeMap[w.key];
      const row = document.createElement("div");
      row.className = "gf-preset-row";

      const nm = document.createElement("span");
      nm.className = "gf-preset-name";
      nm.textContent = info ? (info.tag + " " + w.label) : w.label;
      row.appendChild(nm);

      const bLvl = document.createElement("button");
      bLvl.className = "gf-mini-btn" + (info && info.mode === "upper_level" ? " gf-fav" : "");
      bLvl.textContent = w.key === "acoustics" ? "+L3" : "+L2";
      bLvl.title = "Add on Upper Citadel Level";
      bLvl.dataset.citadelAdd = w.key + ":upper_level";
      bLvl.addEventListener("click", () => {
        window.GreenFairy.proAction("citadel:add:" + w.key + ":upper_level");
        renderCitadelArchitect();
      });
      row.appendChild(bLvl);

      const bPav = document.createElement("button");
      bPav.className = "gf-mini-btn" + (info && info.mode === "pavilion" ? " gf-fav" : "");
      bPav.textContent = "+PAV";
      bPav.title = "Add as Outer Landscape Pavilion";
      bPav.dataset.citadelAdd = w.key + ":pavilion";
      bPav.addEventListener("click", () => {
        window.GreenFairy.proAction("citadel:add:" + w.key + ":pavilion");
        renderCitadelArchitect();
      });
      row.appendChild(bPav);

      if (info) {
        const bGo = document.createElement("button");
        bGo.className = "gf-mini-btn";
        bGo.textContent = "GO";
        bGo.title = "Jump to " + info.name;
        bGo.addEventListener("click", () => {
          window.GreenFairy.proAction("citadel:jump:" + info.room);
        });
        row.appendChild(bGo);

        const bRm = document.createElement("button");
        bRm.className = "gf-mini-btn";
        bRm.textContent = "×";
        bRm.title = "Remove Room";
        bRm.addEventListener("click", () => {
          window.GreenFairy.proAction("citadel:remove:" + w.key);
          renderCitadelArchitect();
        });
        row.appendChild(bRm);
      }
      citadelListEl.appendChild(row);
    }
  }

  async function hydrateExternalAssets() {
    statusMsg.textContent = "Loading assets/manifest.json...";
    const res = await fetch("assets/manifest.json", { cache: "no-cache" });
    if (!res.ok) throw new Error("Failed to fetch assets/manifest.json: " + res.status);
    const manifest = await res.json();
    ensureDir("/assets");

    const list = manifest.assets || [];
    fetchedAssets = [];
    fetchedSet = new Set();
    await Promise.all(list.map((rel) => fetchAssetIntoFS(rel)));

    /* Parse patches/catalog.json to populate 320+ preset selector & Tag Browser */
    try {
      const catBytes = Module.FS.readFile("/assets/patches/catalog.json", { encoding: "utf8" });
      const catJson = JSON.parse(catBytes);
      presetCatalog = catJson.presets || [];
    } catch (_) {
      presetCatalog = [];
    }

    if (presetSelect && presetCatalog.length > 0) {
      presetSelect.innerHTML = "";
      const byRealm = {};
      for (const p of presetCatalog) {
        if (!byRealm[p.realm]) byRealm[p.realm] = [];
        byRealm[p.realm].push(p);
      }
      for (const [realm, items] of Object.entries(byRealm)) {
        const grp = document.createElement("optgroup");
        grp.label = realm.replace(/_/g, " ").toUpperCase();
        for (const it of items) {
          const opt = document.createElement("option");
          opt.value = it.path;
          opt.textContent = it.name;
          grp.appendChild(opt);
        }
        presetSelect.appendChild(grp);
      }
    }
    buildBrowserTags();
    renderPresetBrowser();

    /* Parse melodies/catalog.json to populate 108+ Hans Zimmer cinematic melodies */
    try {
      const melBytes = Module.FS.readFile("/assets/melodies/catalog.json", { encoding: "utf8" });
      const melJson = JSON.parse(melBytes);
      melodyCatalog = melJson.melodies || [];
    } catch (_) {
      melodyCatalog = [];
    }

    if (melodySelect && melodyCatalog.length > 0) {
      melodySelect.innerHTML = "";
      const placeholder = document.createElement("option");
      placeholder.value = "";
      placeholder.textContent = "Melody Loops (" + melodyCatalog.length + ")...";
      melodySelect.appendChild(placeholder);

      const bySuite = {};
      for (const m of melodyCatalog) {
        if (!bySuite[m.suite]) bySuite[m.suite] = [];
        bySuite[m.suite].push(m);
      }
      for (const [suite, items] of Object.entries(bySuite)) {
        const grp = document.createElement("optgroup");
        grp.label = suite.replace(/_/g, " ").toUpperCase();
        for (const it of items) {
          const opt = document.createElement("option");
          opt.value = it.path;
          opt.textContent = it.name + " (" + it.bpm + " BPM)";
          grp.appendChild(opt);
        }
        melodySelect.appendChild(grp);
      }
    }
  }

  async function loadPresetOnDemand(relPath) {
    if (!ready || !relPath) return false;
    await fetchAssetIntoFS(relPath);
    const ptr = Module.stringToNewUTF8(relPath);
    const ok = Module._gf_web_apply_preset_path(ptr) === 1;
    Module._free(ptr);
    if (ok && presetSelect) presetSelect.value = relPath;
    if (ok) renderCitadelArchitect();
    return ok;
  }

  function syncLooperButtons() {
    if (!ready || !Module._gf_web_get_status_json) return;
    try {
      const st = JSON.parse(Module.UTF8ToString(Module._gf_web_get_status_json()));
      const isRec = st.looperState === "recording" || st.looperState === "rec_armed";
      const isPlay = st.looperState === "playing";
      if (recBtn) {
        recBtn.textContent = isRec ? "REC*" : "REC";
        recBtn.classList.toggle("gf-rec-active", isRec);
      }
      if (loopBtn) {
        loopBtn.textContent = isPlay ? "STOP" : "LOOP";
        loopBtn.classList.toggle("gf-loop-active", isPlay);
      }
      if (bpmValEl && typeof st.bpm === "number") {
        bpmValEl.textContent = Math.round(st.bpm) + " BPM";
      }
      if (wavRecBtn) {
        wavRecBtn.classList.toggle("gf-rec-active", !!st.wavRec);
        wavRecBtn.textContent = st.wavRec ? ("REC " + (st.wavRecSec || 0).toFixed(1) + "s") : "REC WAV";
      }
      if (mpeBtn) {
        mpeBtn.classList.toggle("gf-on", !!st.mpe);
        mpeBtn.textContent = st.mpe ? "MPE:ON" : "MPE:OFF";
      }
      if (morphToggleBtn) {
        morphToggleBtn.classList.toggle("gf-on", !!st.morphEnabled);
      }
      if (sceneGrid && typeof st.sceneMask === "number") {
        const btns = sceneGrid.querySelectorAll("button");
        btns.forEach((b, i) => {
          const filled = ((st.sceneMask >> i) & 1) === 1;
          const active = st.activeScene === (i + 1);
          b.classList.toggle("gf-on", active);
          b.textContent = "S" + (i + 1) + (filled ? "*" : "");
        });
      }
      if (proDrawer && proDrawer.classList.contains("gf-open") && (worldSpeedSlider || worldAmpSlider) && Module._gf_web_pro_action) {
        const p = Module.stringToNewUTF8("world:get");
        const outPtr = Module._gf_web_pro_action(p);
        Module._free(p);
        const raw = outPtr ? Module.UTF8ToString(outPtr) : "";
        if (raw && raw[0] === "{") {
          const wm = JSON.parse(raw);
          if (worldSpeedSlider && document.activeElement !== worldSpeedSlider) {
            worldSpeedSlider.value = String(wm.speed);
          }
          if (worldAmpSlider && document.activeElement !== worldAmpSlider) {
            worldAmpSlider.value = String(wm.amp);
          }
          if (worldSpeedValEl) worldSpeedValEl.textContent = wm.speed.toFixed(2) + "x";
          if (worldAmpValEl) worldAmpValEl.textContent = wm.amp.toFixed(2) + "x";
        }
      }
    } catch (_) {}
  }

  async function loadMelodyOnDemand(relPath) {
    if (!ready) return false;
    if (!relPath) {
      window.GreenFairy.looper("stop");
      return true;
    }
    await fetchAssetIntoFS(relPath);
    const ptr = Module.stringToNewUTF8(relPath);
    const ok = Module._gf_web_apply_melody_path(ptr) === 1;
    Module._free(ptr);
    if (ok && melodySelect) melodySelect.value = relPath;
    syncLooperButtons();
    return ok;
  }

  let lastLiveInputMs = 0;

  function markLiveInput() {
    lastLiveInputMs = Date.now();
  }

  function scheduleBackgroundVaultWarmup() {
    const combined = presetCatalog.concat(melodyCatalog);
    let idx = 0;
    function stepBatch() {
      if (idx >= combined.length) return;
      if (Date.now() - lastLiveInputMs < 900) {
        setTimeout(stepBatch, 300);
        return;
      }
      const batch = combined.slice(idx, idx + 3);
      idx += 3;
      Promise.all(batch.map((p) => fetchAssetIntoFS(p.path).catch(() => {}))).finally(() => {
        setTimeout(stepBatch, 180);
      });
    }
    setTimeout(stepBatch, 900);
  }

  function unlockAudio() {
    markLiveInput();
    if (ready && Module._gf_web_resume_audio) {
      Module._gf_web_resume_audio();
    }
    if (window.SDL3 && window.SDL3.audioContext && window.SDL3.audioContext.state === "suspended") {
      window.SDL3.audioContext.resume();
    }
  }

  function viewportDims() {
    const rect = canvas.getBoundingClientRect();
    const w = Math.max(Math.round(rect.width || window.innerWidth || 320), 320);
    const h = Math.max(Math.round(rect.height || window.innerHeight || 240), 240);
    return [w, h];
  }

  function triggerDownloadBlob(blob, filename) {
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = filename;
    document.body.appendChild(a);
    a.click();
    setTimeout(() => { document.body.removeChild(a); URL.revokeObjectURL(url); }, 100);
  }

  function initWebMIDI() {
    if (!navigator.requestMIDIAccess) {
      if (midiBadge) midiBadge.textContent = "MIDI: N/A";
      return;
    }
    navigator.requestMIDIAccess({ sysex: false }).then((access) => {
      function attachInputs() {
        midiInputsCount = 0;
        access.inputs.forEach((inp) => {
          midiInputsCount++;
          inp.onmidimessage = (msg) => {
            if (!ready || !msg.data || msg.data.length < 2) return;
            unlockAudio();
            const s = msg.data[0];
            const d1 = msg.data[1] || 0;
            const d2 = msg.data.length > 2 ? msg.data[2] : 0;
            if (Module._gf_web_midi) Module._gf_web_midi(s, d1, d2);
          };
        });
        if (midiBadge) midiBadge.textContent = "MIDI: " + midiInputsCount + " IN";
      }
      attachInputs();
      access.onstatechange = attachInputs;
    }).catch(() => {
      if (midiBadge) midiBadge.textContent = "MIDI: BLOCKED";
    });
  }

  function bindProDrawer() {
    if (proBtn && proDrawer) {
      proBtn.addEventListener("click", () => {
        proDrawer.classList.toggle("gf-open");
        proBtn.classList.toggle("gf-on", proDrawer.classList.contains("gf-open"));
      });
    }
    if (tapBtn) tapBtn.addEventListener("click", () => { unlockAudio(); window.GreenFairy.clockTap(performance.now() * 0.001); syncLooperButtons(); });
    if (nudgeDnBtn) nudgeDnBtn.addEventListener("click", () => { window.GreenFairy.clockNudge(-0.05); });
    if (nudgeUpBtn) nudgeUpBtn.addEventListener("click", () => { window.GreenFairy.clockNudge(0.05); });
    if (wavRecBtn) {
      wavRecBtn.addEventListener("click", () => {
        unlockAudio();
        const st = window.GreenFairy.getStatus();
        if (st && st.wavRec) window.GreenFairy.wavRecStop();
        else window.GreenFairy.wavRecStart(60);
        syncLooperButtons();
      });
    }
    if (wavDlBtn) {
      wavDlBtn.addEventListener("click", () => {
        const bytes = window.GreenFairy.wavRecBuildBytes();
        if (bytes && bytes.length > 44) {
          triggerDownloadBlob(new Blob([bytes], { type: "audio/wav" }), "green_fairy_stem.wav");
        }
      });
    }
    if (exportLuaBtn) {
      exportLuaBtn.addEventListener("click", () => {
        const st = window.GreenFairy.getStatus();
        const name = (st && st.preset) ? st.preset : "User Patch";
        const src = window.GreenFairy.exportPresetLua(name);
        if (src && src.length > 16) {
          const slug = name.toLowerCase().replace(/[^a-z0-9]+/g, "_") + ".lua";
          triggerDownloadBlob(new Blob([src], { type: "text/plain;charset=utf-8" }), slug);
        }
      });
    }
    if (abCmpBtn) abCmpBtn.addEventListener("click", () => { window.GreenFairy.proAction("preset:ab_toggle"); });
    if (mpeBtn) mpeBtn.addEventListener("click", () => { window.GreenFairy.proAction("midi:mpe_toggle"); syncLooperButtons(); });
    if (wavImportBtn && wavFileInput) {
      wavImportBtn.addEventListener("click", () => wavFileInput.click());
      wavFileInput.addEventListener("change", async () => {
        const f = wavFileInput.files && wavFileInput.files[0];
        if (!f) return;
        const buf = new Uint8Array(await f.arrayBuffer());
        window.GreenFairy.importWavBytes(0, buf, f.name, 0);
        wavFileInput.value = "";
      });
    }
    if (storeABtn) storeABtn.addEventListener("click", () => { window.GreenFairy.morphStoreA(); syncLooperButtons(); });
    if (storeBBtn) storeBBtn.addEventListener("click", () => { window.GreenFairy.morphStoreB(); syncLooperButtons(); });
    if (morphSlider) {
      morphSlider.addEventListener("input", () => {
        const v = parseFloat(morphSlider.value);
        window.GreenFairy.setParam("morph.ab_enabled", 1.0);
        window.GreenFairy.setParam("morph.ab", v);
        if (morphReadout) morphReadout.textContent = Math.round(v * 100) + "%";
        syncLooperButtons();
      });
    }
    if (morphToggleBtn) {
      morphToggleBtn.addEventListener("click", () => {
        window.GreenFairy.proAction("morph:toggle");
        syncLooperButtons();
      });
    }
    if (sceneSaveModeBtn) {
      sceneSaveModeBtn.addEventListener("click", () => {
        sceneSaveMode = !sceneSaveMode;
        sceneSaveModeBtn.textContent = sceneSaveMode ? "SAVE MODE: ON" : "SAVE MODE: OFF";
        sceneSaveModeBtn.classList.toggle("gf-rec-active", sceneSaveMode);
      });
    }
    if (sceneGrid) {
      sceneGrid.innerHTML = "";
      for (let i = 1; i <= 8; i++) {
        const b = document.createElement("button");
        b.className = "gf-btn";
        b.textContent = "S" + i;
        b.addEventListener("click", (e) => {
          unlockAudio();
          if (sceneSaveMode || e.shiftKey) {
            window.GreenFairy.morphStoreScene(i - 1, "Scene " + i);
            sceneSaveMode = false;
            if (sceneSaveModeBtn) {
              sceneSaveModeBtn.textContent = "SAVE MODE: OFF";
              sceneSaveModeBtn.classList.remove("gf-rec-active");
            }
          } else {
            window.GreenFairy.morphRecallScene(i - 1, 0.35);
          }
          syncLooperButtons();
        });
        sceneGrid.appendChild(b);
      }
    }
    if (browserSearch) {
      browserSearch.addEventListener("input", renderPresetBrowser);
      for (const evName of ["keydown", "keyup", "keypress"]) {
        browserSearch.addEventListener(evName, (e) => { e.stopPropagation(); });
      }
    }
    if (browserFavsBtn) {
      browserFavsBtn.addEventListener("click", () => {
        favOnly = !favOnly;
        browserFavsBtn.classList.toggle("gf-on", favOnly);
        renderPresetBrowser();
      });
    }
    if (citadelClearBtn) {
      citadelClearBtn.addEventListener("click", () => {
        window.GreenFairy.proAction("citadel:clear");
        renderCitadelArchitect();
      });
    }
    if (worldSpeedSlider) {
      worldSpeedSlider.addEventListener("input", () => {
        const v = parseFloat(worldSpeedSlider.value);
        window.GreenFairy.setWorldMotion(v, null);
      });
    }
    if (worldAmpSlider) {
      worldAmpSlider.addEventListener("input", () => {
        const v = parseFloat(worldAmpSlider.value);
        window.GreenFairy.setWorldMotion(null, v);
      });
    }
    if (worldMotionResetBtn) {
      worldMotionResetBtn.addEventListener("click", () => {
        window.GreenFairy.setWorldMotion(0.45, 0.55);
      });
    }
    renderCitadelArchitect();

    /* Drag-and-Drop .wav directly onto the 3D Synth Canvas */
    window.addEventListener("dragover", (e) => {
      e.preventDefault();
      if (dropOverlay) dropOverlay.classList.add("gf-active");
    });
    window.addEventListener("dragleave", (e) => {
      if (e.relatedTarget === null && dropOverlay) dropOverlay.classList.remove("gf-active");
    });
    window.addEventListener("drop", async (e) => {
      e.preventDefault();
      if (dropOverlay) dropOverlay.classList.remove("gf-active");
      const files = e.dataTransfer && e.dataTransfer.files;
      if (!files || files.length === 0) return;
      for (const f of files) {
        if (f.name.toLowerCase().endsWith(".wav") || f.type === "audio/wav") {
          const buf = new Uint8Array(await f.arrayBuffer());
          window.GreenFairy.importWavBytes(0, buf, f.name, 0);
          break;
        }
      }
    });
  }

  function bindInputs() {
    const touchSlotMap = new Map();
    let nextTouchSlot = 10;
    let lastTouchMs = 0;

    function allocTouchSlot(identifier) {
      if (touchSlotMap.has(identifier)) return touchSlotMap.get(identifier);
      const slot = nextTouchSlot;
      nextTouchSlot = nextTouchSlot >= 999 ? 10 : nextTouchSlot + 1;
      touchSlotMap.set(identifier, slot);
      return slot;
    }

    function canvasCoords(clientX, clientY) {
      const rect = canvas.getBoundingClientRect();
      const sx = canvas.width / Math.max(rect.width, 1);
      const sy = canvas.height / Math.max(rect.height, 1);
      return [(clientX - rect.left) * sx, (clientY - rect.top) * sy];
    }

    canvas.addEventListener("touchstart", (e) => {
      e.preventDefault();
      lastTouchMs = Date.now();
      unlockAudio();
      if (!ready) return;
      for (const t of e.changedTouches) {
        const slot = allocTouchSlot(t.identifier);
        const [x, y] = canvasCoords(t.clientX, t.clientY);
        Module._gf_web_pointer_ex(0, slot, x, y, 0);
      }
    }, { passive: false });

    canvas.addEventListener("touchmove", (e) => {
      e.preventDefault();
      lastTouchMs = Date.now();
      if (!ready) return;
      for (const t of e.changedTouches) {
        const slot = allocTouchSlot(t.identifier);
        const [x, y] = canvasCoords(t.clientX, t.clientY);
        Module._gf_web_pointer_ex(1, slot, x, y, 0);
      }
    }, { passive: false });

    function onTouchEnd(e) {
      e.preventDefault();
      lastTouchMs = Date.now();
      if (!ready) return;
      for (const t of e.changedTouches) {
        const slot = touchSlotMap.get(t.identifier) ?? allocTouchSlot(t.identifier);
        touchSlotMap.delete(t.identifier);
        const [x, y] = canvasCoords(t.clientX, t.clientY);
        Module._gf_web_pointer_ex(2, slot, x, y, 0);
      }
    }
    canvas.addEventListener("touchend", onTouchEnd, { passive: false });
    canvas.addEventListener("touchcancel", onTouchEnd, { passive: false });

    let mouseButton = -1;
    function isSyntheticMouse() {
      return touchSlotMap.size > 0 || (Date.now() - lastTouchMs) < 650;
    }

    canvas.addEventListener("mousedown", (e) => {
      if (isSyntheticMouse()) return;
      unlockAudio();
      canvas.focus();
      mouseButton = e.button;
      if (!ready) return;
      const [x, y] = canvasCoords(e.clientX, e.clientY);
      const extra = (e.button === 2 ? 2 : 0) + (e.shiftKey ? 1 : 0);
      Module._gf_web_pointer_ex(0, 1, x, y, extra);
    });
    window.addEventListener("mousemove", (e) => {
      if (!ready || isSyntheticMouse()) return;
      const [x, y] = canvasCoords(e.clientX, e.clientY);
      const extra = (mouseButton === 2 ? 2 : 0) + (e.shiftKey ? 1 : 0);
      Module._gf_web_pointer_ex(1, 1, x, y, extra);
    });
    window.addEventListener("mouseup", (e) => {
      if (mouseButton < 0 || !ready || isSyntheticMouse()) return;
      mouseButton = -1;
      const [x, y] = canvasCoords(e.clientX, e.clientY);
      Module._gf_web_pointer_ex(2, 1, x, y, 0);
    });
    canvas.addEventListener("wheel", (e) => {
      if (!ready) return;
      e.preventDefault();
      const [x, y] = canvasCoords(e.clientX, e.clientY);
      const dir = e.deltaY < 0 ? 1.0 : -1.0;
      const fine = e.shiftKey ? 0.16 : 1.0;
      Module._gf_web_pointer_ex(3, 1, x, y, dir * fine);
    }, { passive: false });

    function mapKeyCode(e) {
      if (e.key === "Escape") return 27;
      if (e.key === "ArrowUp") return 119;
      if (e.key === "ArrowDown") return 115;
      if (e.key === "ArrowLeft") return 97;
      if (e.key === "ArrowRight") return 100;
      if (e.key && e.key.length === 1) return e.key.charCodeAt(0);
      return -1;
    }

    window.addEventListener("keydown", (e) => {
      const ae = document.activeElement;
      if (e.repeat || !ready || ae === presetSelect || ae === melodySelect || (ae && ae.tagName === "INPUT")) return;
      if (e.key === " ") e.preventDefault();
      unlockAudio();
      const kc = mapKeyCode(e);
      if (kc > 0) {
        Module._gf_web_key(kc, 1);
        syncLooperButtons();
      }
    });
    window.addEventListener("keyup", (e) => {
      const ae = document.activeElement;
      if (!ready || (ae && ae.tagName === "INPUT")) return;
      const kc = mapKeyCode(e);
      if (kc > 0) Module._gf_web_key(kc, 0);
    });

    function handleViewportResize() {
      const [w, h] = viewportDims();
      canvas.width = w;
      canvas.height = h;
      if (ready && Module._gf_web_resize) {
        Module._gf_web_resize(w, h);
      }
      if (!window.GreenFairyXR.isActive()) {
        syncMode(detectInputMode());
      }
    }
    window.addEventListener("resize", handleViewportResize);
    if (window.visualViewport) {
      window.visualViewport.addEventListener("resize", handleViewportResize);
    }

    if (presetSelect) {
      presetSelect.addEventListener("change", () => {
        unlockAudio();
        loadPresetOnDemand(presetSelect.value);
        canvas.focus();
      });
    }
    if (mutateBtn) {
      mutateBtn.addEventListener("click", () => {
        unlockAudio();
        window.GreenFairy.mutate("mutate", 0.32, 0.45);
      });
    }
    if (melodySelect) {
      melodySelect.addEventListener("change", () => {
        unlockAudio();
        loadMelodyOnDemand(melodySelect.value);
        canvas.focus();
      });
    }
    if (recBtn) {
      recBtn.addEventListener("click", () => {
        unlockAudio();
        window.GreenFairy.looper("record");
        canvas.focus();
      });
    }
    if (loopBtn) {
      loopBtn.addEventListener("click", () => {
        unlockAudio();
        window.GreenFairy.looper("play_toggle");
        canvas.focus();
      });
    }
    setInterval(syncLooperButtons, 350);

    audioBtn.addEventListener("click", unlockAudio);
    xrBtn.addEventListener("click", async () => {
      unlockAudio();
      if (window.GreenFairyXR.isActive()) {
        await window.GreenFairyXR.exit();
      } else {
        await window.GreenFairyXR.enter(canvas, xrBtn, (inXR) => {
          syncMode(inXR ? 2 : detectInputMode());
        });
      }
    });

    bindProDrawer();
    initWebMIDI();
  }

  window.GreenFairy = {
    isReady: () => ready,
    getFetchedAssets: () => fetchedAssets.slice(),
    getCatalog: () => presetCatalog.slice(),
    getMelodyCatalog: () => melodyCatalog.slice(),
    getMode: () => modeLabel(currentMode).toLowerCase(),
    getStatus: () => {
      if (!ready || !Module._gf_web_get_status_json) return null;
      return JSON.parse(Module.UTF8ToString(Module._gf_web_get_status_json()));
    },
    setMode: (m) => syncMode(m === "xr" ? 2 : (m === "touch" ? 1 : 0)),
    teleportRoom: (r) => { if (ready) Module._gf_web_teleport_room(r); },
    teleportOutside: () => { if (ready && Module._gf_web_teleport_outside) Module._gf_web_teleport_outside(); },
    setWorldMotion: (speed, amp) => {
      if (!ready) return null;
      let raw = "";
      if (typeof speed === "number" && Number.isFinite(speed)) {
        raw = window.GreenFairy.proAction("world:speed:" + speed.toFixed(3));
      }
      if (typeof amp === "number" && Number.isFinite(amp)) {
        raw = window.GreenFairy.proAction("world:amp:" + amp.toFixed(3));
      }
      if (!raw || raw[0] !== "{") raw = window.GreenFairy.proAction("world:get");
      try {
        const wm = JSON.parse(raw);
        if (worldSpeedSlider) worldSpeedSlider.value = String(wm.speed);
        if (worldAmpSlider) worldAmpSlider.value = String(wm.amp);
        if (worldSpeedValEl) worldSpeedValEl.textContent = wm.speed.toFixed(2) + "x";
        if (worldAmpValEl) worldAmpValEl.textContent = wm.amp.toFixed(2) + "x";
        return wm;
      } catch (_) { return null; }
    },
    getWorldMotion: () => {
      if (!ready) return null;
      try { return JSON.parse(window.GreenFairy.proAction("world:get")); } catch (_) { return null; }
    },
    focusRack: (id) => { if (ready) Module._gf_web_focus_rack(id); },
    exitFocus: () => { if (ready) Module._gf_web_exit_focus(); },
    loadPreset: (relPath) => loadPresetOnDemand(relPath),
    loadMelody: (relPath) => loadMelodyOnDemand(relPath),
    looper: (action = "play_toggle") => {
      if (!ready || !Module._gf_web_looper_action) return false;
      const p = Module.stringToNewUTF8(action);
      const ok = Module._gf_web_looper_action(p) === 1;
      Module._free(p);
      syncLooperButtons();
      return ok;
    },
    connectCable: (src, dst, gain = 0.8) => {
      if (!ready) return 0;
      const p0 = Module.stringToNewUTF8(src);
      const p1 = Module.stringToNewUTF8(dst);
      const cid = Module._gf_web_connect_cable(p0, p1, gain);
      Module._free(p0);
      Module._free(p1);
      return cid;
    },
    disconnectPort: (port) => {
      if (!ready) return 0;
      const p = Module.stringToNewUTF8(port);
      const n = Module._gf_web_disconnect_port(p);
      Module._free(p);
      return n;
    },
    mutate: (act = "mutate", depth = 0.32, rand = 0.45) => {
      if (!ready) return;
      const p = Module.stringToNewUTF8(act);
      Module._gf_web_mutator(p, depth, rand);
      Module._free(p);
    },
    noteOn: (n, v) => { unlockAudio(); if (ready) Module._gf_web_note_on(n, v ?? 0.85); },
    noteOff: (n) => { if (ready) Module._gf_web_note_off(n); },
    sendMidi: (status, d1, d2) => { if (ready && Module._gf_web_midi) Module._gf_web_midi(status, d1 ?? 0, d2 ?? 0); },
    setParam: (name, val) => {
      if (!ready || !Module._gf_web_set_param) return false;
      const p = Module.stringToNewUTF8(name);
      const ok = Module._gf_web_set_param(p, val) === 1;
      Module._free(p);
      return ok;
    },
    getParam: (name) => {
      if (!ready || !Module._gf_web_get_param) return 0;
      const p = Module.stringToNewUTF8(name);
      const v = Module._gf_web_get_param(p);
      Module._free(p);
      return v;
    },
    clockTap: (tSec) => (ready && Module._gf_web_clock_tap) ? Module._gf_web_clock_tap(tSec ?? performance.now() * 0.001) : 112.0,
    clockNudge: (deltaBeats) => { if (ready && Module._gf_web_clock_nudge) Module._gf_web_clock_nudge(deltaBeats ?? 0.05); },
    wavRecStart: (maxSec = 60) => (ready && Module._gf_web_wav_rec_start) ? Module._gf_web_wav_rec_start(maxSec) === 1 : false,
    wavRecStop: () => (ready && Module._gf_web_wav_rec_stop) ? Module._gf_web_wav_rec_stop() : 0,
    wavRecBuildBytes: () => {
      if (!ready || !Module._gf_web_wav_rec_build) return new Uint8Array(0);
      const ptr = Module._gf_web_wav_rec_build();
      const sz = Module._gf_web_wav_rec_size();
      if (!ptr || sz <= 0) return new Uint8Array(0);
      return new Uint8Array(Module.HEAPU8.subarray(ptr, ptr + sz));
    },
    exportPresetLua: (name = "User Patch") => {
      if (!ready || !Module._gf_web_export_preset_lua) return "";
      const p = Module.stringToNewUTF8(name);
      const outPtr = Module._gf_web_export_preset_lua(p);
      Module._free(p);
      return outPtr ? Module.UTF8ToString(outPtr) : "";
    },
    importWavBytes: (slot, u8, name = "User Sample", autoCh = 0) => {
      if (!ready || !Module._gf_web_import_wav || !u8 || u8.length < 44) return false;
      const bytes = u8 instanceof Uint8Array ? u8 : new Uint8Array(u8);
      const bufPtr = Module._malloc(bytes.length);
      Module.HEAPU8.set(bytes, bufPtr);
      const nmPtr = Module.stringToNewUTF8(name);
      const ok = Module._gf_web_import_wav(slot ?? 0, bufPtr, bytes.length, nmPtr, autoCh ?? 0) === 1;
      Module._free(nmPtr);
      Module._free(bufPtr);
      return ok;
    },
    morphStoreA: (name = "Slot A") => {
      if (!ready || !Module._gf_web_morph_store_a) return false;
      const p = Module.stringToNewUTF8(name);
      const ok = Module._gf_web_morph_store_a(p) === 1;
      Module._free(p);
      return ok;
    },
    morphStoreB: (name = "Slot B") => {
      if (!ready || !Module._gf_web_morph_store_b) return false;
      const p = Module.stringToNewUTF8(name);
      const ok = Module._gf_web_morph_store_b(p) === 1;
      Module._free(p);
      return ok;
    },
    morphStoreScene: (idx, name = "Scene") => {
      if (!ready || !Module._gf_web_morph_store_scene) return false;
      const p = Module.stringToNewUTF8(name);
      const ok = Module._gf_web_morph_store_scene(idx, p) === 1;
      Module._free(p);
      return ok;
    },
    morphRecallScene: (idx, glideSec = 0.35) => {
      if (!ready || !Module._gf_web_morph_recall_scene) return false;
      return Module._gf_web_morph_recall_scene(idx, glideSec) === 1;
    },
    proAction: (action) => {
      if (!ready || !Module._gf_web_pro_action) return "";
      const p = Module.stringToNewUTF8(action);
      const outPtr = Module._gf_web_pro_action(p);
      Module._free(p);
      const res = outPtr ? Module.UTF8ToString(outPtr) : "";
      syncLooperButtons();
      return res;
    },
    setXY: (x, y) => { if (ready) Module._gf_web_set_xy(x, y); },
    setVoxels: (en) => { if (ready) Module._gf_web_set_voxels(en ? 1 : 0); },
    enterXR: () => window.GreenFairyXR.enter(canvas, xrBtn, (inXR) => syncMode(inXR ? 2 : detectInputMode())),
    exitXR: () => window.GreenFairyXR.exit(),
  };

  window.Module = {
    canvas: canvas,
    onRuntimeInitialized: async function () {
      try {
        const [w, h] = viewportDims();
        canvas.width = w;
        canvas.height = h;
        await hydrateExternalAssets();
        const mode = detectInputMode();
        const dirPtr = Module.stringToNewUTF8("/assets");
        const rc = Module._gf_web_start(dirPtr, w, h, mode);
        Module._free(dirPtr);
        if (rc !== 0) throw new Error("gf_web_start returned " + rc);
        canvas.width = w;
        canvas.height = h;
        if (Module._gf_web_resize) Module._gf_web_resize(w, h);
        bindInputs();
        await window.GreenFairyXR.checkSupport(xrBtn);
        loadingEl.style.display = "none";
        ready = true;
        syncMode(mode);
        renderCitadelArchitect();
        scheduleBackgroundVaultWarmup();
      } catch (err) {
        statusMsg.textContent = "Boot error: " + err.message;
        console.error(err);
      }
    },
  };
})();
