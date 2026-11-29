#include "dsp/wav_recorder.h"

#include "core/math3d.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void gf_wav_rec_init(GFWavRecorder *r) {
    if (!r) return;
    memset(r, 0, sizeof(*r));
    atomic_init(&r->recording, false);
    atomic_init(&r->frames_recorded, 0u);
}

void gf_wav_rec_destroy(GFWavRecorder *r) {
    if (!r) return;
    atomic_store_explicit(&r->recording, false, memory_order_release);
    free(r->pcm);
    r->pcm = NULL;
    r->max_frames = 0u;
    atomic_store_explicit(&r->frames_recorded, 0u, memory_order_relaxed);
}

bool gf_wav_rec_start(GFWavRecorder *r, uint32_t sample_rate, uint32_t max_seconds) {
    if (!r) return false;
    atomic_store_explicit(&r->recording, false, memory_order_release);
    uint32_t sr = (sample_rate >= 8000u) ? sample_rate : 44100u;
    uint32_t secs = (max_seconds >= 1u && max_seconds <= 180u) ? max_seconds : 60u;
    uint32_t needed = sr * secs;
    if (r->max_frames < needed || !r->pcm) {
        int16_t *buf = (int16_t *)malloc((size_t)needed * 2u * sizeof(int16_t));
        if (!buf) return false;
        free(r->pcm);
        r->pcm = buf;
        r->max_frames = needed;
    }
    r->sample_rate = sr;
    atomic_store_explicit(&r->frames_recorded, 0u, memory_order_relaxed);
    atomic_store_explicit(&r->recording, true, memory_order_release);
    return true;
}

void gf_wav_rec_stop(GFWavRecorder *r) {
    if (!r) return;
    atomic_store_explicit(&r->recording, false, memory_order_release);
}

void gf_wav_rec_clear(GFWavRecorder *r) {
    if (!r) return;
    atomic_store_explicit(&r->recording, false, memory_order_release);
    atomic_store_explicit(&r->frames_recorded, 0u, memory_order_relaxed);
}

bool gf_wav_rec_is_recording(const GFWavRecorder *r) {
    return r && atomic_load_explicit(&r->recording, memory_order_acquire);
}

uint32_t gf_wav_rec_frames(const GFWavRecorder *r) {
    return r ? (uint32_t)atomic_load_explicit(&r->frames_recorded, memory_order_acquire) : 0u;
}

float gf_wav_rec_seconds(const GFWavRecorder *r) {
    if (!r || r->sample_rate == 0u) return 0.0f;
    return (float)gf_wav_rec_frames(r) / (float)r->sample_rate;
}

void gf_wav_rec_capture_sample(GFWavRecorder *r, float l, float r_ch) {
    if (!r || !r->pcm) return;
    if (!atomic_load_explicit(&r->recording, memory_order_acquire)) return;
    uint32_t idx = (uint32_t)atomic_load_explicit(&r->frames_recorded, memory_order_relaxed);
    if (idx >= r->max_frames) {
        atomic_store_explicit(&r->recording, false, memory_order_release);
        return;
    }
    r->pcm[(size_t)idx * 2u + 0u] = (int16_t)(gf_clampf(l, -1.0f, 1.0f) * 32767.0f);
    r->pcm[(size_t)idx * 2u + 1u] = (int16_t)(gf_clampf(r_ch, -1.0f, 1.0f) * 32767.0f);
    atomic_store_explicit(&r->frames_recorded, idx + 1u, memory_order_release);
}

static void wr_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

uint8_t *gf_wav_rec_build_wav_bytes(const GFWavRecorder *r, size_t *out_size) {
    if (out_size) *out_size = 0;
    if (!r || !r->pcm || r->sample_rate == 0u) return NULL;
    uint32_t frames = gf_wav_rec_frames(r);
    if (frames == 0u) return NULL;

    uint32_t data_bytes = frames * 4u;
    size_t total = 44u + (size_t)data_bytes;
    uint8_t *out = (uint8_t *)malloc(total);
    if (!out) return NULL;

    memcpy(out + 0, "RIFF", 4);
    wr_u32(out + 4, 36u + data_bytes);
    memcpy(out + 8, "WAVEfmt ", 8);
    wr_u32(out + 16, 16u);
    wr_u16(out + 20, 1u);
    wr_u16(out + 22, 2u);
    wr_u32(out + 24, r->sample_rate);
    wr_u32(out + 28, r->sample_rate * 4u);
    wr_u16(out + 32, 4u);
    wr_u16(out + 34, 16u);
    memcpy(out + 36, "data", 4);
    wr_u32(out + 40, data_bytes);

    uint8_t *dst = out + 44;
    for (uint32_t i = 0; i < frames * 2u; ++i) {
        wr_u16(dst + (size_t)i * 2u, (uint16_t)r->pcm[i]);
    }
    if (out_size) *out_size = total;
    return out;
}

bool gf_wav_rec_save_file(const GFWavRecorder *r, const char *path) {
    if (!path || path[0] == '\0') return false;
    size_t sz = 0;
    uint8_t *bytes = gf_wav_rec_build_wav_bytes(r, &sz);
    if (!bytes || sz == 0) return false;
    FILE *fp = fopen(path, "wb");
    if (!fp) { free(bytes); return false; }
    bool ok = (fwrite(bytes, 1, sz, fp) == sz);
    fclose(fp);
    free(bytes);
    return ok;
}
