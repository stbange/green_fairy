#!/usr/bin/env node
/**
 * Green Fairy v2.0 Automated Web, Mobile Touch & WebXR 7-Room E2E Suite (Playwright)
 */
import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const { chromium } = require("playwright-core");

const MIME = {
  ".html": "text/html; charset=utf-8",
  ".js": "application/javascript; charset=utf-8",
  ".wasm": "application/wasm",
  ".json": "application/json",
  ".lua": "text/plain; charset=utf-8",
  ".glsl": "text/plain; charset=utf-8",
  ".obj": "text/plain; charset=utf-8",
  ".gfvox": "text/plain; charset=utf-8",
  ".fnt": "text/plain; charset=utf-8",
  ".tga": "application/octet-stream",
  ".wav": "audio/wav",
};

function startStaticServer(rootDir) {
  const httpLog = [];
  return new Promise((resolve) => {
    const server = http.createServer((req, res) => {
      const cleanUrl = (req.url || "/").split("?")[0];
      httpLog.push(cleanUrl);
      const rel = cleanUrl === "/" ? "green_fairy.html" : cleanUrl.replace(/^\/+/, "");
      const full = path.resolve(rootDir, rel);
      if (!full.startsWith(path.resolve(rootDir)) || !fs.existsSync(full)) {
        res.writeHead(404);
        res.end("Not found");
        return;
      }
      const ext = path.extname(full);
      res.writeHead(200, { "Content-Type": MIME[ext] || "application/octet-stream" });
      fs.createReadStream(full).pipe(res);
    });
    server.listen(0, "127.0.0.1", () => {
      const { port } = server.address();
      resolve({ server, url: `http://127.0.0.1:${port}/green_fairy.html`, httpLog });
    });
  });
}

function assert(cond, msg) {
  if (!cond) throw new Error("E2E ASSERT FAILED: " + msg);
}

const WEBXR_MOCK_INIT = () => {
  window.__xrStats = { sessions: 0, frames: 0, ended: 0 };
  class MockXRWebGLLayer {
    constructor(session, gl) {
      this.session = session;
      this.framebuffer = null;
      this.framebufferWidth = gl.drawingBufferWidth || 960;
      this.framebufferHeight = gl.drawingBufferHeight || 720;
    }
    getViewport(view) {
      const half = Math.floor(this.framebufferWidth / 2);
      return { x: view.eye === "right" ? half : 0, y: 0, width: half, height: this.framebufferHeight };
    }
  }
  window.XRWebGLLayer = MockXRWebGLLayer;
  const idMat = new Float32Array([1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,-4,1]);
  const projMat = new Float32Array([1.2,0,0,0, 0,1.6,0,0, 0,0,-1.02,-1, 0,0,-0.2,0]);

  Object.defineProperty(navigator, "xr", {
    configurable: true,
    value: {
      async isSessionSupported(mode) {
        return mode === "immersive-vr";
      },
      async requestSession(mode) {
        if (mode !== "immersive-vr") throw new Error("Unsupported XR mode");
        window.__xrStats.sessions++;
        let alive = true;
        const listeners = {};
        const ctrl = {
          rayOrigin: [0, 1.5, 0],
          rayDir: [0, 0, -1],
          teleportRoom: 0,
          gamepad: { buttons: [{ pressed: false, value: 0 }, { pressed: false, value: 0 }] },
        };
        const session = {
          renderState: { baseLayer: null },
          inputSources: [ctrl],
          updateRenderState(st) { Object.assign(this.renderState, st); },
          async requestReferenceSpace() { return {}; },
          addEventListener(ev, fn) { (listeners[ev] ||= []).push(fn); },
          requestAnimationFrame(cb) {
            if (!alive) return 0;
            return window.requestAnimationFrame((ts) => {
              if (!alive) return;
              const f = ++window.__xrStats.frames;
              /*
               * Frame 2: Teleport XR player into Room 1 (Oscillator Conservatory, spawn at (0, 1.62, -14.8), yaw=0).
               * Osc 2 center rack sits at world (0, 1.54, -22.55):
               *   - osc2.audio_out jack is at local (-0.575, -0.74) => world (-0.575, 0.80, -22.534)
               *   - osc2.fm_in jack is at local (-0.115, -0.74)     => world (-0.115, 0.80, -22.534)
               * In Room 1 local stage coordinates (origin = (0, 0, -14.8)):
               *   - rayOrigin (-0.575, 0.80, -5.0) shooting (0, 0, -1) hits osc2.audio_out!
               *   - rayOrigin (-0.115, 0.80, -5.0) shooting (0, 0, -1) hits osc2.fm_in!
               */
              ctrl.teleportRoom = (f === 2) ? 1 : 0;
              if (f === 4) {
                ctrl.rayOrigin = [-0.575, 0.80, -5.0];
                ctrl.rayDir = [0, 0, -1];
                ctrl.gamepad.buttons[0] = { pressed: true, value: 1.0 };
              } else if (f === 5 || f === 6) {
                ctrl.rayOrigin = [-0.115, 0.80, -5.0];
                ctrl.rayDir = [0, 0, -1];
                ctrl.gamepad.buttons[0] = { pressed: true, value: 1.0 };
              } else if (f === 7) {
                ctrl.rayOrigin = [-0.115, 0.80, -5.0];
                ctrl.rayDir = [0, 0, -1];
                ctrl.gamepad.buttons[0] = { pressed: false, value: 0.0 };
              } else {
                ctrl.gamepad.buttons[0] = { pressed: false, value: 0.0 };
              }

              const frame = {
                getViewerPose() {
                  return {
                    views: [
                      { eye: "left",  transform: { inverse: { matrix: idMat } }, projectionMatrix: projMat },
                      { eye: "right", transform: { inverse: { matrix: idMat } }, projectionMatrix: projMat },
                    ],
                  };
                },
              };
              cb(ts, frame);
            });
          },
          async end() {
            if (!alive) return;
            alive = false;
            window.__xrStats.ended++;
            for (const fn of (listeners.end || [])) fn();
          },
        };
        return session;
      },
    },
  });
};

async function main() {
  const buildDir = path.resolve(process.argv[2] || "build/web-emscripten");
  assert(fs.existsSync(path.join(buildDir, "green_fairy.html")), `Missing ${buildDir}/green_fairy.html`);
  assert(fs.existsSync(path.join(buildDir, "assets", "manifest.json")), "Missing sibling assets/manifest.json");
  assert(fs.existsSync(path.join(buildDir, "assets", "patches", "catalog.json")), "Missing sibling assets/patches/catalog.json");

  const { server, url, httpLog } = await startStaticServer(buildDir);
  const chromePath = process.env.CHROMIUM_BIN || "/usr/bin/chromium";
  const browser = await chromium.launch({
    executablePath: fs.existsSync(chromePath) ? chromePath : undefined,
    headless: true,
    args: [
      "--no-sandbox",
      "--use-gl=angle",
      "--use-angle=swiftshader",
      "--enable-webgl",
      "--ignore-gpu-blocklist",
    ],
  });

  try {
    // ---------------- Scenario 1: Desktop 7-Room Navigation, On-Demand 320-Preset Fetch & Cable Patching ----------------
    {
      const ctx = await browser.newContext({ viewport: { width: 1280, height: 720 } });
      const page = await ctx.newPage();
      const errors = [];
      page.on("pageerror", (e) => errors.push(e.message));
      page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });

      const t0 = Date.now();
      await page.goto(url, { waitUntil: "domcontentloaded" });
      await page.waitForFunction(() => window.GreenFairy && window.GreenFairy.isReady(), null, { timeout: 20000 });
      const bootMs = Date.now() - t0;

      const bootInfo = await page.evaluate(() => ({
        fetchedCount: window.GreenFairy.getFetchedAssets().length,
        catalogCount: window.GreenFairy.getCatalog().length,
        melodyCount: window.GreenFairy.getMelodyCatalog().length,
        mode: window.GreenFairy.getMode(),
        status: window.GreenFairy.getStatus(),
      }));
      assert(bootInfo.mode === "desktop", `Expected desktop mode, got ${bootInfo.mode}`);
      assert(bootInfo.catalogCount === 380, `Expected 380 presets in catalog, got ${bootInfo.catalogCount}`);
      assert(bootInfo.melodyCount === 108, `Expected 108 Hans Zimmer melodies in catalog, got ${bootInfo.melodyCount}`);
      assert(bootInfo.fetchedCount < 140, `Boot should not eagerly block on all 380+108 files (fetched ${bootInfo.fetchedCount})`);
      assert(bootInfo.status.worldTheme === "emerald_cavern", `Expected Emerald Sanctum Choir -> emerald_cavern, got ${bootInfo.status.worldTheme}`);

      // Preset-driven 3D world transitions: Starfall Sanctuary -> starfall_cosmos, Medusa Jellyfish -> biolum_ocean
      const okStarfall = await page.evaluate(() => window.GreenFairy.loadPreset("patches/fantasy_realms/37_starfall_sanctuary.lua"));
      assert(okStarfall, "On-demand loadPreset for Starfall Sanctuary failed");
      let st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.worldTheme === "starfall_cosmos", `Expected Starfall Sanctuary -> starfall_cosmos, got ${st.worldTheme}`);

      const okJelly = await page.evaluate(() => window.GreenFairy.loadPreset("patches/bioluminescent_abyss/04_medusa_jellyfish_pulse.lua"));
      assert(okJelly, "On-demand loadPreset for Medusa Jellyfish Pulse failed");
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.worldTheme === "biolum_ocean", `Expected Medusa Jellyfish Pulse -> biolum_ocean, got ${st.worldTheme}`);

      // Click directly on the big Desktop 49-key chromatic piano (bottom strip, white key + raised black key)
      await page.mouse.move(140, 675);
      await page.mouse.down();
      await page.waitForTimeout(160);
      const stPianoW = await page.evaluate(() => window.GreenFairy.getStatus());
      await page.mouse.up();
      assert(stPianoW.activeVoices >= 1, `Expected Desktop 49-key piano white key to trigger voice, got ${stPianoW.activeVoices}`);

      // On-demand HTTP preset loading across Deep Space & Astral Choirs realms
      const okSpace = await page.evaluate(() => window.GreenFairy.loadPreset("patches/deep_space/05_oort_cloud_dust.lua"));
      assert(okSpace, "On-demand loadPreset for Deep Space failed");
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.realm === "deep_space" && st.preset.includes("Oort Cloud"), `Unexpected preset status: ${JSON.stringify(st)}`);
      assert(httpLog.some((u) => u.includes("patches/deep_space/05_oort_cloud_dust.lua")), "Preset was not fetched via HTTP");

      const okChoir = await page.evaluate(() => window.GreenFairy.loadPreset("patches/astral_choirs/04_starlight_soprano_veil.lua"));
      assert(okChoir, "On-demand loadPreset for Astral Choirs failed");

      // On-demand HTTP loading of slow ambient cinematic Hans Zimmer melodies across suites
      const okZimmer = await page.evaluate(() => window.GreenFairy.loadMelody("melodies/desert_prophecies/05_shai_hulud_seismic_chant.lua"));
      assert(okZimmer, "On-demand loadMelody for Desert Prophecies failed");
      await page.waitForTimeout(150);
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.looperState === "playing" && st.melody.includes("Shai Hulud"), `Unexpected melody status: ${JSON.stringify(st)}`);
      assert(httpLog.some((u) => u.includes("melodies/desert_prophecies/05_shai_hulud_seismic_chant.lua")), "Melody was not fetched via HTTP");
      await page.evaluate(() => window.GreenFairy.looper("stop"));

      // Live Phrase Recording & Loop Playback: click REC -> play 2 notes -> click REC -> verify continuous loop!
      await page.click("#gf-rec-btn");
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.looperState === "rec_armed", `Expected rec_armed after clicking #gf-rec-btn, got ${st.looperState}`);
      await page.keyboard.down("z");
      await page.waitForTimeout(160);
      await page.keyboard.up("z");
      await page.keyboard.down("c");
      await page.waitForTimeout(160);
      await page.keyboard.up("c");
      await page.click("#gf-rec-btn");
      await page.waitForTimeout(120);
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.looperState === "playing" && st.loopEvents === 2, `Expected recorded 2-note loop playing, got ${JSON.stringify(st)}`);
      await page.click("#gf-loop-btn"); // Stop loop before next check

      // Navigate across rooms (1..7 quick jump + 8:OUT exterior Citadel grounds + WASD walk) and verify frustum culling
      await page.keyboard.press("1");
      await page.waitForTimeout(120);
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.room === 1 && st.isOutside === false, `Expected inside room 1 after key '1', got ${JSON.stringify(st)}`);
      assert(st.visibleRooms < 7, `Expected room frustum culling (<7 visible rooms), got ${st.visibleRooms}`);

      // Teleport outside onto surrounding landscape overlook, verify exterior position & return to Room 1
      await page.evaluate(() => window.GreenFairy.teleportOutside());
      await page.waitForTimeout(120);
      const stOut = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(stOut.isOutside === true && Math.hypot(stOut.posX, stOut.posZ) > 35.0,
        `Expected exterior Citadel grounds position after teleportOutside, got ${JSON.stringify(stOut)}`);
      await page.keyboard.press("1");
      await page.waitForTimeout(100);

      // Focus onto Rack 0 and unfocus via Escape
      await page.evaluate(() => window.GreenFairy.focusRack(0));
      await page.waitForTimeout(200);
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.camMode === "focus" && st.focusedRack === 0, `Expected Rack-Focus on rack 0, got ${JSON.stringify(st)}`);

      await page.keyboard.press("Escape");
      await page.waitForTimeout(150);
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.camMode === "walk", `Expected return to Free-Walk after Escape, got ${st.camMode}`);

      // Live modular cable unplugging & cross-room re-patching + Mutator + polyphonic notes
      const cablesBefore = st.cableCount;
      const removed = await page.evaluate(() => window.GreenFairy.disconnectPort("flt2.in"));
      assert(removed >= 1, "Expected >=1 cable disconnected from flt2.in");
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.cableCount === cablesBefore - removed, "Cable count did not decrease on disconnect");

      const newCid = await page.evaluate(() => window.GreenFairy.connectCable("osc2.audio_out", "reverb.in", 0.75));
      assert(newCid > 0, "Expected valid cable ID when connecting osc2.audio_out -> reverb.in");
      await page.click("#gf-mutate-btn");
      await page.keyboard.down("z");
      await page.keyboard.down("c");
      await page.waitForTimeout(250);
      st = await page.evaluate(() => window.GreenFairy.getStatus());
      await page.keyboard.up("z");
      await page.keyboard.up("c");

      assert(st.activeVoices >= 2, `Expected >=2 active voices, got ${st.activeVoices}`);
      assert(st.drawCalls >= 10, `Expected rich 3D room drawCalls >= 10, got ${st.drawCalls}`);

      // --- Tier 1-3 Pro Upgrade Verification (MIDI/MPE, DJ FX, Clock, Export, WAV REC, Morph/Scenes, Tag Browser, .wav Drop) ---
      // Tier 1: MIDI Sustain (CC64), Pitch Bend, DJ Bipolar Filter, Mouse Wheel
      await page.evaluate(() => {
        window.GreenFairy.sendMidi(0xB0, 64, 127);
        window.GreenFairy.noteOn(60, 0.9);
      });
      await page.waitForTimeout(80);
      await page.evaluate(() => window.GreenFairy.noteOff(60));
      await page.waitForTimeout(80);
      let stPro = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(stPro.sustain === true && stPro.activeVoices >= 1, `Expected CC64 sustain to hold voice: ${JSON.stringify(stPro)}`);
      await page.evaluate(() => {
        window.GreenFairy.sendMidi(0xB0, 64, 0);
        window.GreenFairy.sendMidi(0xE0, 0, 127);
        window.GreenFairy.setParam("dj.filter", -0.6);
      });
      await page.waitForFunction(() => {
        const s = window.GreenFairy.getStatus();
        return s && s.pitchBend > 0.5;
      }, null, { timeout: 3000 });
      stPro = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(stPro.pitchBend > 0.5, `Expected positive pitch bend, got ${stPro.pitchBend}`);
      assert(stPro.djFilter < -0.5, `Expected negative DJ bipolar filter, got ${stPro.djFilter}`);
      await page.evaluate(() => {
        window.GreenFairy.sendMidi(0xE0, 0, 64);
        window.GreenFairy.setParam("dj.filter", 0.0);
      });
      await page.mouse.move(640, 360);
      await page.mouse.wheel(0, -120);

      // Tier 2: Tap Tempo, Beat Nudge, 4-Lane Looper, .lua Preset Export, A/B Compare, Mutator Locks, Live WAV REC
      const t2Res = await page.evaluate(() => {
        window.GreenFairy.clockTap(1.0);
        window.GreenFairy.clockTap(1.5);
        window.GreenFairy.clockTap(2.0);
        const bpm = window.GreenFairy.clockTap(2.5);
        window.GreenFairy.clockNudge(0.05);
        const lOk = window.GreenFairy.looper("lane:2") && window.GreenFairy.looper("mute")
                 && window.GreenFairy.looper("solo") && window.GreenFairy.looper("lane:1");
        const luaSrc = window.GreenFairy.exportPresetLua("E2E Pro Patch");
        const ab1 = window.GreenFairy.proAction("preset:ab_toggle");
        const ab2 = window.GreenFairy.proAction("preset:ab_toggle");
        const lk1 = window.GreenFairy.proAction("mutator:lock:filter");
        const lk2 = window.GreenFairy.proAction("mutator:lock:filter");
        const recStarted = window.GreenFairy.wavRecStart(10);
        window.GreenFairy.noteOn(52, 0.9);
        window.GreenFairy.noteOn(59, 0.85);
        return { bpm, lOk, luaHasApply: luaSrc.includes("Gen.apply_patch"), abOk: !!(ab1 && ab2), lkOk: !!(lk1 && lk2), recStarted };
      });
      assert(Math.abs(t2Res.bpm - 120.0) < 2.0, `Expected Tap Tempo ~120 BPM, got ${t2Res.bpm}`);
      assert(t2Res.lOk, "Expected 4-lane looper actions (lane/mute/solo) to succeed");
      assert(t2Res.luaHasApply, "Expected .lua preset export to contain Gen.apply_patch");
      assert(t2Res.abOk && t2Res.lkOk, "Expected A/B Compare and Mutator Lock actions to succeed");
      assert(t2Res.recStarted, "Expected Live WAV REC start to succeed");
      await page.waitForTimeout(240);
      const wavInfo = await page.evaluate(() => {
        window.GreenFairy.noteOff(52);
        window.GreenFairy.noteOff(59);
        const frames = window.GreenFairy.wavRecStop();
        const bytes = window.GreenFairy.wavRecBuildBytes();
        const riff = bytes.length >= 12 ? String.fromCharCode(bytes[0], bytes[1], bytes[2], bytes[3]) : "";
        const wave = bytes.length >= 12 ? String.fromCharCode(bytes[8], bytes[9], bytes[10], bytes[11]) : "";
        return { frames, byteLen: bytes.length, riff, wave };
      });
      assert(wavInfo.riff === "RIFF" && wavInfo.wave === "WAVE" && wavInfo.byteLen > 44 && wavInfo.frames > 0,
        `Invalid Live WAV export header: ${JSON.stringify(wavInfo)}`);

      // Tier 3: Visual Preset Vault (Cyberpunk Megacity + Sound Roles + Quick Stepper), Pro Drawer, Morph & Scenes, MPE, Runtime .wav Import
      const allTagged = await page.evaluate(() => window.GreenFairy.getCatalog().every((p) => Array.isArray(p.tags) && p.tags.length >= 1));
      assert(allTagged, "Expected all 380 presets in catalog.json to have sonic tags");

      await page.click("#gf-presets-btn");
      await page.waitForSelector("#gf-preset-vault.gf-open", { timeout: 3000 });
      await page.click('#gf-vault-realms .gf-realm-item[data-realm="cyberpunk_megacity"]');
      await page.waitForTimeout(80);
      const cpRows = await page.locator("#gf-vault-list .gf-vault-row").count();
      assert(cpRows === 20, `Expected 20 presets in Cyberpunk Megacity realm, got ${cpRows}`);
      await page.click('#gf-vault-roles .gf-tag[data-role="bass"]');
      await page.waitForTimeout(60);
      const cpBassRows = await page.locator("#gf-vault-list .gf-vault-row").count();
      assert(cpBassRows >= 3 && cpBassRows < 20, `Expected >=3 cyberpunk bass presets, got ${cpBassRows}`);
      // Click first filtered Cyberpunk Bass preset to load it on demand over HTTP
      await page.locator("#gf-vault-list .gf-vault-row .gf-vault-meta").first().click();
      await page.waitForTimeout(160);
      const selectedAfterVault = await page.locator("#gf-preset-select").inputValue();
      assert(selectedAfterVault.startsWith("patches/cyberpunk_megacity/"),
        `Expected Cyberpunk preset loaded from Vault, got ${selectedAfterVault}`);
      // Clear role filter and test quick Next/Prev stepper buttons in top bar
      await page.click('#gf-vault-roles .gf-tag[data-role="all"]');
      await page.waitForTimeout(40);
      await page.click("#gf-preset-next");
      await page.waitForTimeout(160);
      const steppedNext = await page.locator("#gf-preset-select").inputValue();
      assert(steppedNext !== selectedAfterVault && steppedNext.startsWith("patches/cyberpunk_megacity/"),
        `Expected #gf-preset-next to step within Cyberpunk realm, got ${steppedNext}`);
      await page.click("#gf-preset-prev");
      await page.waitForTimeout(160);
      const steppedPrev = await page.locator("#gf-preset-select").inputValue();
      assert(steppedPrev === selectedAfterVault,
        `Expected #gf-preset-prev to step back to ${selectedAfterVault}, got ${steppedPrev}`);
      await page.click("#gf-vault-close");
      await page.waitForTimeout(60);

      await page.click("#gf-pro-btn");
      await page.waitForSelector("#gf-pro-drawer.gf-open", { timeout: 3000 });
      await page.fill("#gf-browser-search", "starfall");
      await page.waitForTimeout(80);
      const searchRows = await page.locator("#gf-browser-list .gf-preset-row").count();
      assert(searchRows >= 1 && searchRows < 25, `Expected search 'starfall' to filter presets, got ${searchRows}`);
      // Toggle favorite on first search result, then verify Favorites filter shows it
      await page.locator("#gf-browser-list .gf-preset-row").first().locator(".gf-mini-btn").last().click();
      await page.fill("#gf-browser-search", "");
      await page.click("#gf-browser-favs-btn");
      await page.waitForTimeout(60);
      const favRows = await page.locator("#gf-browser-list .gf-preset-row").count();
      assert(favRows === 1, `Expected 1 favorited preset in Favorites filter, got ${favRows}`);
      await page.click("#gf-browser-favs-btn");
      await page.click('#gf-tag-bar .gf-tag[data-tag="pad"]');
      await page.waitForTimeout(60);
      const padRows = await page.locator("#gf-browser-list .gf-preset-row").count();
      assert(padRows >= 5, `Expected >=5 presets matching 'pad' tag, got ${padRows}`);
      await page.click('#gf-tag-bar .gf-tag[data-tag="pad"]');

      const t3Res = await page.evaluate(async () => {
        const okA = window.GreenFairy.morphStoreA("Slot A");
        await window.GreenFairy.loadPreset("patches/fantasy_realms/37_starfall_sanctuary.lua");
        const okB = window.GreenFairy.morphStoreB("Slot B");
        window.GreenFairy.setParam("morph.ab_enabled", 1.0);
        window.GreenFairy.setParam("morph.ab", 0.5);
        const okScSave = window.GreenFairy.morphStoreScene(0, "Scene 1");
        const okScRec = window.GreenFairy.morphRecallScene(0, 0.05);
        const stMorph = window.GreenFairy.getStatus();

        window.GreenFairy.proAction("midi:mpe_toggle");
        const stMpeOn = window.GreenFairy.getStatus();
        window.GreenFairy.sendMidi(0x92, 60, 100);
        window.GreenFairy.sendMidi(0xE2, 0, 120);
        window.GreenFairy.sendMidi(0x82, 60, 0);
        window.GreenFairy.proAction("midi:mpe_toggle");
        const stMpeOff = window.GreenFairy.getStatus();

        // Synthesize valid 16-bit mono 44.1kHz WAV in memory and import into sample slot 0
        const nSamp = 512;
        const buf = new ArrayBuffer(44 + nSamp * 2);
        const dv = new DataView(buf);
        const wrStr = (o, s) => { for (let i = 0; i < s.length; i++) dv.setUint8(o + i, s.charCodeAt(i)); };
        wrStr(0, "RIFF"); dv.setUint32(4, 36 + nSamp * 2, true); wrStr(8, "WAVE");
        wrStr(12, "fmt "); dv.setUint32(16, 16, true); dv.setUint16(20, 1, true); dv.setUint16(22, 1, true);
        dv.setUint32(24, 44100, true); dv.setUint32(28, 88200, true); dv.setUint16(32, 2, true); dv.setUint16(34, 16, true);
        wrStr(36, "data"); dv.setUint32(40, nSamp * 2, true);
        for (let i = 0; i < nSamp; i++) dv.setInt16(44 + i * 2, Math.round(Math.sin(i * 0.08) * 20000), true);
        const okWav = window.GreenFairy.importWavBytes(0, new Uint8Array(buf), "WebDrop.wav", 0);
        const stFinal = window.GreenFairy.getStatus();
        return { okA, okB, okScSave, okScRec, stMorph, mpeOn: stMpeOn.mpe, mpeOff: stMpeOff.mpe, okWav, sample0: stFinal.sample0 };
      });
      assert(t3Res.okA && t3Res.okB && t3Res.stMorph.hasA && t3Res.stMorph.hasB && t3Res.stMorph.morphEnabled,
        `Dual-Preset A<->B Morph failed: ${JSON.stringify(t3Res.stMorph)}`);
      assert(t3Res.okScSave && t3Res.okScRec && ((t3Res.stMorph.sceneMask & 1) === 1),
        `Scene snapshot recall failed: ${JSON.stringify(t3Res.stMorph)}`);
      assert(t3Res.mpeOn === true && t3Res.mpeOff === false, `MPE toggle failed: on=${t3Res.mpeOn}, off=${t3Res.mpeOff}`);
      assert(t3Res.okWav && t3Res.sample0 === "WebDrop.wav", `Runtime .wav import failed: ${JSON.stringify(t3Res)}`);

      // Citadel Modular Expansions: Add L3 Observatory & Outer Pavilion via Web Pro Drawer + Load 9th Realm Grand Preset
      await page.click('#gf-citadel-list button[data-citadel-add="acoustics:upper_level"]');
      await page.click('#gf-citadel-list button[data-citadel-add="resonator:pavilion"]');
      await page.waitForTimeout(80);
      const expRes = await page.evaluate(async () => {
        const listRaw = window.GreenFairy.proAction("citadel:list");
        window.GreenFairy.proAction("citadel:jump:12");
        const stL3 = window.GreenFairy.getStatus();
        const okGrand = await window.GreenFairy.loadPreset("patches/citadel_expansions/40_grand_five_wing_sovereign_citadel.lua");
        const grandList = JSON.parse(window.GreenFairy.proAction("citadel:list") || "[]");
        window.GreenFairy.proAction("citadel:jump:8");
        const stL2 = window.GreenFairy.getStatus();
        window.GreenFairy.noteOn(60, 0.9);
        return { listRaw, stL3, okGrand, grandCount: grandList.length, stL2 };
      });
      await page.waitForTimeout(140);
      await page.evaluate(() => window.GreenFairy.noteOff(60));
      assert(expRes.stL3.level === 2 && expRes.stL3.posY > 11.5, `Expected Level 3 elevation (posY>11.5), got ${JSON.stringify(expRes.stL3)}`);
      assert(expRes.okGrand && expRes.grandCount === 5, `Expected Grand 5-Wing preset to auto-spawn 5 rooms, got ${JSON.stringify(expRes)}`);
      assert(expRes.stL2.level === 1 && expRes.stL2.posY > 6.5, `Expected Level 2 elevation (posY>6.5), got ${JSON.stringify(expRes.stL2)}`);

      // World Motion Speed & Amplitude slide rulers in Sound Lab drawer
      const wmRes = await page.evaluate(() => {
        const defWm = window.GreenFairy.getWorldMotion();
        const updWm = window.GreenFairy.setWorldMotion(0.85, 0.30);
        document.getElementById("gf-world-motion-reset")?.click();
        const rstWm = window.GreenFairy.getWorldMotion();
        return { defWm, updWm, rstWm };
      });
      assert(wmRes.defWm && Math.abs(wmRes.defWm.speed - 0.45) < 0.05 && Math.abs(wmRes.defWm.amp - 0.55) < 0.05,
        `Unexpected default world motion: ${JSON.stringify(wmRes.defWm)}`);
      assert(wmRes.updWm && Math.abs(wmRes.updWm.speed - 0.85) < 0.05 && Math.abs(wmRes.updWm.amp - 0.30) < 0.05,
        `setWorldMotion failed: ${JSON.stringify(wmRes.updWm)}`);
      assert(wmRes.rstWm && Math.abs(wmRes.rstWm.speed - 0.45) < 0.05 && Math.abs(wmRes.rstWm.amp - 0.55) < 0.05,
        `World motion reset failed: ${JSON.stringify(wmRes.rstWm)}`);

      await page.click("#gf-pro-btn"); // close drawer cleanly

      const shot = await page.screenshot();
      assert(shot.length > 4000, `Canvas screenshot unexpectedly small (${shot.length} bytes)`);
      assert(errors.length === 0, `Desktop console/page errors: ${errors.join("; ")}`);
      console.log(`PASS [Web Desktop 7-Room + Pro T1-T3]: bootMs=${bootMs}ms, presets=${bootInfo.catalogCount}, melodies=${bootInfo.melodyCount}, cables=${st.cableCount}, wavBytes=${wavInfo.byteLen}`);
      await ctx.close();
    }

    // ---------------- Scenario 2: Mobile Touch 3D Walk/Look, Multi-Finger Stability, Rack Focus & Multi-Touch Notes ----------------
    {
      const ctx = await browser.newContext({
        viewport: { width: 390, height: 844 },
        deviceScaleFactor: 3,
        hasTouch: true,
        isMobile: true,
      });
      const page = await ctx.newPage();
      const cdp = await ctx.newCDPSession(page);
      const errors = [];
      page.on("pageerror", (e) => errors.push(e.message));
      page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });

      await page.goto(url, { waitUntil: "domcontentloaded" });
      await page.waitForFunction(() => window.GreenFairy && window.GreenFairy.isReady(), null, { timeout: 20000 });
      await page.waitForTimeout(250);

      const mode = await page.evaluate(() => window.GreenFairy.getMode());
      const badge = await page.locator("#gf-mode-badge").textContent();
      assert(mode === "touch" && badge.includes("TOUCH"), `Expected mobile touch mode, got mode=${mode}, badge=${badge}`);

      // 2a. Real CDP 1-finger drag on open 3D sky/archway (x: 60->140, y: 230->210): verify calm, smooth yaw/pitch with zero jumps
      const st0 = await page.evaluate(() => window.GreenFairy.getStatus());
      await cdp.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [{ x: 60, y: 230, id: 0 }] });
      let prevYaw = st0.yaw;
      for (let i = 1; i <= 4; i++) {
        await cdp.send("Input.dispatchTouchEvent", { type: "touchMove", touchPoints: [{ x: 60 + i * 20, y: 230 - i * 5, id: 0 }] });
        await page.waitForTimeout(25);
        const sti = await page.evaluate(() => window.GreenFairy.getStatus());
        const dYaw = sti.yaw - prevYaw;
        assert(dYaw > 0.01 && dYaw < 0.20, `Expected smooth positive 1-finger yaw step, got dYaw=${dYaw}`);
        prevYaw = sti.yaw;
      }
      await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });

      // 2b. Real CDP 2-finger pinch/glide on open 3D space: verify yaw does NOT ping-pong wildly between fingers!
      const stBefore2F = await page.evaluate(() => window.GreenFairy.getStatus());
      await cdp.send("Input.dispatchTouchEvent", {
        type: "touchStart",
        touchPoints: [{ x: 70, y: 250, id: 1 }, { x: 310, y: 250, id: 2 }],
      });
      for (let i = 1; i <= 4; i++) {
        await cdp.send("Input.dispatchTouchEvent", {
          type: "touchMove",
          touchPoints: [{ x: 70 - i * 4, y: 250 - i * 6, id: 1 }, { x: 310 + i * 4, y: 250 - i * 6, id: 2 }],
        });
        await page.waitForTimeout(25);
        const st2 = await page.evaluate(() => window.GreenFairy.getStatus());
        assert(Math.abs(st2.yaw - stBefore2F.yaw) < 0.02, `2-finger walk must not spin camera yaw (${stBefore2F.yaw} -> ${st2.yaw})`);
        assert(st2.drawCalls >= 100, `Expected intact 3D room rendering during 2-finger gesture, got drawCalls=${st2.drawCalls}`);
      }
      await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });

      // 2c. Simultaneous 2-finger multi-touch chord on bottom keyboard + virtual walk pad drag
      await cdp.send("Input.dispatchTouchEvent", {
        type: "touchStart",
        touchPoints: [{ x: 55, y: 790, id: 3 }, { x: 235, y: 790, id: 4 }, { x: 65, y: 650, id: 5 }],
      });
      await cdp.send("Input.dispatchTouchEvent", {
        type: "touchMove",
        touchPoints: [{ x: 55, y: 790, id: 3 }, { x: 235, y: 790, id: 4 }, { x: 65, y: 605, id: 5 }],
      });
      await page.waitForTimeout(180);

      const stVoices = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(stVoices.activeVoices >= 2, `Expected >=2 simultaneous multi-touch voices, got ${stVoices.activeVoices}`);
      await cdp.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });

      // Focus rack on mobile & inspect status
      await page.evaluate(() => window.GreenFairy.focusRack(0));
      await page.waitForTimeout(180);
      const st = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(st.mode === "touch", `Expected status.mode == touch, got ${st.mode}`);
      assert(st.camMode === "focus", `Expected mobile rack focus active, got ${st.camMode}`);
      assert(errors.length === 0, `Mobile console/page errors: ${errors.join("; ")}`);
      console.log(`PASS [Web Mobile Touch]: mode=${st.mode}, voices=${stVoices.activeVoices}, yaw=${prevYaw.toFixed(3)}, camMode=${st.camMode}`);
      await ctx.close();
    }

    // ---------------- Scenario 3: WebXR Stereo 7-Room Teleport & 6DoF XR Ray Cable Patching ----------------
    {
      const ctx = await browser.newContext({ viewport: { width: 960, height: 720 } });
      await ctx.addInitScript(WEBXR_MOCK_INIT);
      const page = await ctx.newPage();
      const errors = [];
      page.on("pageerror", (e) => errors.push(e.message));
      page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });

      await page.goto(url, { waitUntil: "domcontentloaded" });
      await page.waitForFunction(() => window.GreenFairy && window.GreenFairy.isReady(), null, { timeout: 20000 });
      await page.waitForFunction(() => !document.getElementById("gf-xr-btn").disabled, null, { timeout: 5000 });

      const preXR = await page.evaluate(() => window.GreenFairy.getStatus());

      await page.click("#gf-xr-btn");
      await page.waitForFunction(() => window.__xrStats && window.__xrStats.frames >= 9, null, { timeout: 10000 });

      const stXR = await page.evaluate(() => window.GreenFairy.getStatus());
      assert(stXR.mode === "xr", `Expected XR mode active, got ${stXR.mode}`);
      assert(stXR.xrFrames >= 8, `Expected >=8 stereo XR frames rendered in C, got ${stXR.xrFrames}`);
      assert(stXR.room === 1, `Expected XR controller teleport to Room 1, got room ${stXR.room}`);
      assert(stXR.cableCount === preXR.cableCount + 1,
        `Expected 6DoF XR laser ray to patch +1 3D cable (${preXR.cableCount} -> ${stXR.cableCount})`);

      await page.evaluate(() => window.GreenFairy.exitXR());
      await page.waitForTimeout(200);
      const modeAfter = await page.evaluate(() => window.GreenFairy.getMode());
      assert(modeAfter === "desktop", `Expected return to desktop mode after XR exit, got ${modeAfter}`);
      assert(errors.length === 0, `WebXR console/page errors: ${errors.join("; ")}`);
      console.log(`PASS [WebXR Stereo 7-Room]: xrFrames=${stXR.xrFrames}, room=${stXR.room}, cables=${preXR.cableCount}->${stXR.cableCount}`);
      await ctx.close();
    }

    console.log("ALL WEB / MOBILE TOUCH / WEBXR 7-ROOM E2E TESTS PASSED!");
  } finally {
    await browser.close();
    server.close();
  }
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
