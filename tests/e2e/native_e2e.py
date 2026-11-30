#!/usr/bin/env python3
"""Green Fairy v2.0 automated native headless E2E verification suite (7 Rooms + Modular Cables + Mutator)."""

import json
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile


def read_ppm(path):
    with open(path, "rb") as f:
        magic = f.readline().strip()
        assert magic == b"P6", f"Expected P6 PPM, got {magic}"
        dims = f.readline().strip().split()
        w, h = int(dims[0]), int(dims[1])
        maxv = int(f.readline().strip())
        assert maxv == 255
        data = f.read()
        assert len(data) == w * h * 3
        return w, h, data


def frame_diff(a, b):
    return sum(1 for x, y in zip(a, b) if abs(x - y) > 6)


def read_wav_metrics(path):
    with open(path, "rb") as f:
        raw = f.read()
    assert raw[:4] == b"RIFF" and raw[8:12] == b"WAVE", "Invalid WAV header"
    channels = struct.unpack_from("<H", raw, 22)[0]
    sr = struct.unpack_from("<I", raw, 24)[0]
    assert channels == 2 and sr == 44100, f"Unexpected WAV format: ch={channels}, sr={sr}"
    pcm = raw[44:]
    samples = struct.unpack(f"<{len(pcm)//2}h", pcm)
    sq = sum((s / 32768.0) ** 2 for s in samples)
    rms = math.sqrt(sq / max(len(samples), 1))
    peak = max(abs(s) for s in samples) / 32768.0
    return rms, peak, samples


def verify_external_assets_and_clean_src(repo_root, sibling_assets):
    src_dir = os.path.join(repo_root, "src")
    for root, _, files in os.walk(src_dir):
        for fn in files:
            p = os.path.join(root, fn)
            sz = os.path.getsize(p)
            assert sz < 65536, f"Suspiciously large source file (embedded binary asset?): {p} ({sz} bytes)"

    # Verify external 380+ preset vault & 108+ melody vault exist beside binary
    preset_files = []
    for root, _, files in os.walk(os.path.join(sibling_assets, "patches")):
        for fn in files:
            if fn.endswith(".lua"):
                preset_files.append(fn)
    assert len(preset_files) >= 380, f"Expected >=380 external .lua presets beside binary, found {len(preset_files)}"

    with open(os.path.join(sibling_assets, "patches", "catalog.json"), "r", encoding="utf-8") as cf:
        cat_data = json.load(cf)
    presets = cat_data.get("presets", [])
    assert len(presets) >= 380, f"Expected >=380 presets in catalog.json, found {len(presets)}"
    assert all(isinstance(p.get("tags"), list) and len(p["tags"]) >= 1 for p in presets), \
        "Every preset in catalog.json must include deterministic sonic tags"

    melody_files = []
    for root, _, files in os.walk(os.path.join(sibling_assets, "melodies")):
        for fn in files:
            if fn.endswith(".lua"):
                melody_files.append(fn)
    assert len(melody_files) >= 108, f"Expected >=108 external .lua melodies beside binary, found {len(melody_files)}"

    env_assets = [
        "models/citadel_landscape.obj", "models/citadel_bastion.obj",
        "models/citadel_gatehouse.obj", "models/citadel_stairway.obj",
        "models/citadel_level2_ring.obj",
        "models/env_crystal_cluster.obj", "models/env_cave_stalactite.obj",
        "models/env_star_streak.obj", "models/env_planet_ringed.obj",
        "models/env_tree_canopy.obj", "models/env_creature_whale.obj",
        "models/env_creature_jelly.obj", "models/env_creature_bird.obj",
        "sprites/env_star_spark.tga", "sprites/env_butterfly_wisp.tga",
        "voxels/env_emerald_arch.gfvox", "scripts/scene/preset_worlds.lua",
        "scripts/rooms/citadel_expansions.lua",
        "scripts/dsp/scales_chords.lua", "scripts/dsp/preset_io.lua",
        "scripts/dsp/midi_learn.lua", "scripts/dsp/preset_browser.lua",
    ]
    for rel in env_assets:
        assert os.path.isfile(os.path.join(sibling_assets, rel)), f"Missing external env asset: {rel}"


def main():
    if len(sys.argv) < 2:
        print("Usage: native_e2e.py <path/to/green_fairy>", file=sys.stderr)
        return 2

    binary = os.path.abspath(sys.argv[1])
    assert os.path.isfile(binary), f"Binary not found: {binary}"
    sibling_assets = os.path.join(os.path.dirname(binary), "assets")
    assert os.path.isdir(sibling_assets), f"Sibling external assets/ missing next to binary: {sibling_assets}"

    repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    verify_external_assets_and_clean_src(repo_root, sibling_assets)

    with tempfile.TemporaryDirectory(prefix="gf_native_e2e_") as tmp:
        room_ppms = {r: os.path.join(tmp, f"room_{r}.ppm") for r in range(1, 8)}
        ppm_focus = os.path.join(tmp, "r1_focus.ppm")
        ppm_world_emerald = os.path.join(tmp, "world_emerald.ppm")
        ppm_world_starfall = os.path.join(tmp, "world_starfall.ppm")
        ppm_vox_off = os.path.join(tmp, "r6_vox_off.ppm")
        ppm_touch = os.path.join(tmp, "r6_touch.ppm")
        ppm_outside = os.path.join(tmp, "citadel_outside.ppm")

        wav_base = os.path.join(tmp, "base.wav")
        wav_unplugged = os.path.join(tmp, "unplugged.wav")
        wav_repatched = os.path.join(tmp, "repatched.wav")
        wav_mutated = os.path.join(tmp, "mutated.wav")
        wav_sustain = os.path.join(tmp, "sustain.wav")
        wav_live_stem = os.path.join(tmp, "live_stem.wav")
        wav_user_sample = os.path.join(tmp, "user_sample.wav")
        script_path = os.path.join(tmp, "e2e_v2.txt")

        lines = [
            "MODE desktop",
            "VOXELS 1",
        ]
        # 1. Visit and render all 7 interconnected 3D rooms
        for r in range(1, 8):
            lines += [
                f"TELEPORT {r}",
                "STEP 3",
                f"SAVE_PPM {room_ppms[r]}",
            ]

        # 2. Walk from Room 6 toward Room 1, Focus Rack 1 (Osc 2), and Raycast-drag 3D knob
        lines += [
            "TELEPORT 6",
            "WALK 1.0 0.0 6",
            "TELEPORT 1",
            "FOCUS_RACK 1",
            "STEP 14",
            f"SAVE_PPM {ppm_focus}",
            "POINTER down 160 90 0",
            "POINTER move 160 40 0",
            "POINTER up 160 40 0",
            "STEP 2",
            "EXIT_FOCUS",
            "STEP 6",
        ]

        # 3. Preset load + Live Modular Cable Unplugging & Cross-Room Re-Patching + Mutator
        lines += [
            "PRESET patches/crystalline_sanctum/01_hilbert_quartz_prism.lua",
            "NOTE_ON 52 0.88",
            "NOTE_ON 59 0.84",
            "NOTE_ON 64 0.80",
            "STEP 4",
            f"SAVE_WAV {wav_base} 8192",
            # Unplug Master Bus input cables so output goes immediately silent (even while FX tails ring internally!)
            "DISCONNECT_PORT master.in_l",
            "DISCONNECT_PORT master.in_r",
            "STEP 2",
            f"SAVE_WAV {wav_unplugged} 8192",
            # Re-patch Osc 1 & Aetherizer directly across rooms into Master Output Bus!
            "CONNECT osc1.audio_out master.in_l 0.70",
            "CONNECT aether.out master.in_r 0.85",
            "STEP 2",
            f"SAVE_WAV {wav_repatched} 8192",
            # Trigger Absynth Mutator sound breeding
            "MUTATE 0.65 0.90",
            "STEP 2",
            f"SAVE_WAV {wav_mutated} 8192",
            "NOTE_OFF 52",
            "NOTE_OFF 59",
            "NOTE_OFF 64",
            # Record a short 2-note phrase into Looper, release all live keys, and verify looped playback!
            "PRESET patches/fantasy_realms/01_emerald_sanctum_choir.lua",
            "TELEPORT 6",
            "STEP 4",
            f"SAVE_PPM {ppm_world_emerald}",
            "LOOPER record",
            "NOTE_ON 48 0.90",
            "STEP 15",
            "NOTE_OFF 48",
            "NOTE_ON 55 0.88",
            "STEP 15",
            "NOTE_OFF 55",
            "LOOPER record",
            "STEP 4",
            f"SAVE_WAV {os.path.join(tmp, 'looped.wav')} 8192",
            "MELODY melodies/dream_architectures/01_time_in_limbo_cycle.lua",
            "STEP 4",
            "LOOPER stop",
            # Switch preset to Starfall Sanctuary & verify 3D surroundings visibly transform
            "PRESET patches/fantasy_realms/37_starfall_sanctuary.lua",
            "TELEPORT 6",
            "NOTE_ON 67 0.90",
            "STEP 6",
            f"SAVE_PPM {ppm_world_starfall}",
            "NOTE_OFF 67",
            # Voxel & Mobile Touch checks in Room 6
            "PRESET patches/fantasy_realms/01_emerald_sanctum_choir.lua",
            "TELEPORT 6",
            "VOXELS 0",
            "STEP 2",
            f"SAVE_PPM {ppm_vox_off}",
            "MODE touch",
            "STEP 2",
            f"SAVE_PPM {ppm_touch}",
            # 4. Tier 1-3 Sound Designer & Live DJ Pro Upgrade verification
            "MODE desktop",
            "VOXELS 1",
            "MIDI 176 64 127",
            "NOTE_ON 60 0.88",
            "STEP 2",
            "NOTE_OFF 60",
            "STEP 2",
            f"SAVE_WAV {wav_sustain} 4096",
            "MIDI 176 64 0",
            "MIDI 224 0 127",
            "MIDI 224 0 64",
            "SET_PARAM dj.filter -0.55",
            "STEP 2",
            "SET_PARAM dj.filter 0.0",
            "POINTER wheel 160 120 1.0",
            "CLOCK_TAP 1.0",
            "CLOCK_TAP 1.5",
            "CLOCK_TAP 2.0",
            "CLOCK_TAP 2.5",
            "CLOCK_NUDGE 0.05",
            "LOOPER lane:2",
            "LOOPER mute",
            "LOOPER solo",
            "LOOPER lane:1",
            "PRO_ACTION preset:ab_toggle",
            "PRO_ACTION preset:ab_toggle",
            "PRO_ACTION mutator:lock:filter",
            "PRO_ACTION mutator:lock:filter",
            "WAV_REC start",
            "NOTE_ON 52 0.90",
            "NOTE_ON 59 0.86",
            "STEP 8",
            "NOTE_OFF 52",
            "NOTE_OFF 59",
            f"WAV_REC stop {wav_live_stem}",
            f"IMPORT_WAV 0 {wav_live_stem}",
            "SET_PARAM osc1.mode 3",
            "NOTE_ON 60 0.90",
            "STEP 3",
            f"SAVE_WAV {wav_user_sample} 4096",
            "NOTE_OFF 60",
            "PRO_ACTION morph:store_a",
            "PRESET patches/deep_space/05_oort_cloud_dust.lua",
            "PRO_ACTION morph:store_b",
            "PRO_ACTION morph:ab:0.5",
            "PRO_ACTION morph:save:1",
            "PRO_ACTION morph:scene:1",
            "PRO_ACTION midi:mpe_toggle",
            "MIDI 146 62 100",
            "MIDI 226 0 120",
            "MIDI 130 62 0",
            "PRO_ACTION midi:mpe_toggle",
            "TELEPORT_OUT",
            "WALK 0.5 0.4 6",
            "STEP 2",
            f"SAVE_PPM {ppm_outside}",
            "RELOAD",
            "STEP 2",
        ]

        with open(script_path, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")

        env = os.environ.copy()
        env.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        proc = subprocess.run(
            [binary, "--headless", "--width", "320", "--height", "240", "--e2e-script", script_path],
            cwd=tmp,
            env=env,
            capture_output=True,
            text=True,
            timeout=90,
        )
        if proc.returncode != 0:
            print("STDOUT:\n", proc.stdout)
            print("STDERR:\n", proc.stderr)
            raise AssertionError(f"green_fairy exited with code {proc.returncode}")

        # Verify all 7 rooms rendered rich, distinct 3D perspectives
        room_imgs = {}
        for r in range(1, 8):
            w, h, data = read_ppm(room_ppms[r])
            assert (w, h) == (320, 240)
            ucols = len(set(data[i:i + 3] for i in range(0, len(data), 3)))
            assert ucols >= 18, f"Room {r} had too few unique colors ({ucols})"
            room_imgs[r] = data
        for r in range(1, 7):
            d = frame_diff(room_imgs[r], room_imgs[r + 1])
            assert d > 1500, f"Room {r} and Room {r+1} look too similar (diff={d})"

        # Verify Rack-Focus zoom dramatically changes Room 1 framing
        _, _, d_focus = read_ppm(ppm_focus)
        focus_diff = frame_diff(room_imgs[1], d_focus)
        assert focus_diff > 5000, f"Rack-Focus did not zoom camera onto rack (diff={focus_diff})"

        # Verify preset-inspired 3D world transformation (Emerald Sanctum Choir vs Starfall Sanctuary)
        _, _, d_em = read_ppm(ppm_world_emerald)
        _, _, d_sf = read_ppm(ppm_world_starfall)
        world_diff = frame_diff(d_em, d_sf)
        assert world_diff > 4000, f"Preset world switch did not visibly transform 3D surroundings (diff={world_diff})"

        # Verify Voxel toggle & Touch mode diffs
        _, _, d_voff = read_ppm(ppm_vox_off)
        _, _, d_touch = read_ppm(ppm_touch)
        assert frame_diff(d_em, d_voff) > 100, "Voxel toggle had no visual effect"
        assert frame_diff(d_voff, d_touch) > 500, "Mobile touch mode had no visual effect"
        _, _, d_out = read_ppm(ppm_outside)
        out_ucols = len(set(d_out[i:i + 3] for i in range(0, len(d_out), 3)))
        assert out_ucols >= 18 and frame_diff(room_imgs[6], d_out) > 4000, \
            f"Exterior Citadel landscape vista invalid (ucols={out_ucols})"

        # Verify Modular Cable Unplugging & Re-Patching + Mutator Audio Changes!
        rms_base, pk_base, smp_base = read_wav_metrics(wav_base)
        rms_unp, _, _ = read_wav_metrics(wav_unplugged)
        rms_rep, pk_rep, smp_rep = read_wav_metrics(wav_repatched)
        rms_mut, pk_mut, smp_mut = read_wav_metrics(wav_mutated)
        rms_loop, pk_loop, _ = read_wav_metrics(os.path.join(tmp, "looped.wav"))

        assert rms_base > 0.02 and pk_base <= 1.0, f"Base preset audio invalid: rms={rms_base:.4f}, peak={pk_base:.4f}"
        assert rms_unp < rms_base * 0.25, f"Unplugging osc->filter cables did not attenuate signal! ({rms_unp:.4f} vs {rms_base:.4f})"
        assert rms_rep > 0.02 and pk_rep <= 1.0, f"Re-patched cross-room cable did not restore audio! (rms={rms_rep:.4f})"
        rep_wave_diff = sum(abs(a - b) for a, b in zip(smp_base[:4000], smp_rep[:4000])) / 4000.0
        assert rep_wave_diff > 20.0, f"Re-patched topology produced identical waveform (diff={rep_wave_diff})"
        assert rms_mut > 0.015 and pk_mut <= 1.0, f"Mutated audio invalid: rms={rms_mut:.4f}, peak={pk_mut:.4f}"
        mut_wave_diff = sum(abs(a - b) for a, b in zip(smp_rep[:4000], smp_mut[:4000])) / 4000.0
        assert mut_wave_diff > 10.0, f"Mutator did not alter audio waveform (diff={mut_wave_diff})"
        assert rms_loop > 0.01 and pk_loop <= 1.0, f"Recorded phrase loop audio invalid: rms={rms_loop:.4f}, peak={pk_loop:.4f}"

        # Verify Tier 1-3 Pro Upgrade audio outputs (MIDI Sustain, Live WAV Stem REC, Runtime .wav Sample Import)
        rms_sus, pk_sus, _ = read_wav_metrics(wav_sustain)
        rms_stem, pk_stem, _ = read_wav_metrics(wav_live_stem)
        rms_usr, pk_usr, _ = read_wav_metrics(wav_user_sample)
        assert rms_sus > 0.005 and pk_sus <= 1.0, f"MIDI Sustain audio invalid: rms={rms_sus:.4f}, peak={pk_sus:.4f}"
        assert rms_stem > 0.005 and pk_stem <= 1.0, f"Live WAV REC stem invalid: rms={rms_stem:.4f}, peak={pk_stem:.4f}"
        assert rms_usr > 0.003 and pk_usr <= 1.0, f"Imported user .wav sample playback invalid: rms={rms_usr:.4f}, peak={pk_usr:.4f}"

        # Verify external Lua hot-override without recompiling C
        custom_assets = os.path.join(tmp, "custom_assets")
        shutil.copytree(sibling_assets, custom_assets)
        with open(os.path.join(custom_assets, "scripts", "main.lua"), "a", encoding="utf-8") as f:
            f.write('\ngf.log("E2E_EXTERNAL_ASSET_MODIFIED_MARKER")\n')
        short_script = os.path.join(tmp, "short.txt")
        with open(short_script, "w", encoding="utf-8") as f:
            f.write("STEP 1\n")
        proc2 = subprocess.run(
            [binary, "--assets", custom_assets, "--headless", "--width", "320", "--height", "240", "--e2e-script", short_script],
            cwd=tmp, env=env, capture_output=True, text=True, timeout=60,
        )
        assert proc2.returncode == 0 and "E2E_EXTERNAL_ASSET_MODIFIED_MARKER" in (proc2.stdout + proc2.stderr)

        # Verify standard SDL3 interactive main loop + audio callback + keyboard/mouse events
        env_audio = env.copy()
        env_audio["SDL_AUDIODRIVER"] = "dummy"
        proc3 = subprocess.run(
            [binary, "--width", "320", "--height", "240", "--frames", "5"],
            cwd=tmp, env=env_audio, capture_output=True, text=True, timeout=60,
        )
        assert proc3.returncode == 0, (
            f"Interactive SDL3 loop failed (rc={proc3.returncode}):\n"
            f"STDOUT:\n{proc3.stdout}\nSTDERR:\n{proc3.stderr}"
        )

        proc4 = subprocess.run([binary, "--invalid-option"], cwd=tmp, env=env, capture_output=True, text=True, timeout=15)
        assert proc4.returncode == 2

        print(
            f"NATIVE 7-ROOM + PRO E2E PASS: 7_rooms=DISTINCT, focus_diff={focus_diff}, "
            f"rms(base={rms_base:.3f} -> unplugged={rms_unp:.4f} -> repatched={rms_rep:.3f} -> mutated={rms_mut:.3f}, "
            f"sustain={rms_sus:.3f}, stem={rms_stem:.3f}, user_wav={rms_usr:.3f}), external_vault=320+_OK"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
