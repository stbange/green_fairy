#ifndef GF_DSP_WAV_RECORDER_H
#define GF_DSP_WAV_RECORDER_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct GFWavRecorder {
    int16_t *pcm; /* Pre-allocated stereo interleaved int16 buffer (max_frames * 2) */
    uint32_t max_frames;
    uint32_t sample_rate;
    atomic_bool recording;
    atomic_uint_least32_t frames_recorded;
} GFWavRecorder;

void     gf_wav_rec_init(GFWavRecorder *r);
void     gf_wav_rec_destroy(GFWavRecorder *r);
bool     gf_wav_rec_start(GFWavRecorder *r, uint32_t sample_rate, uint32_t max_seconds);
void     gf_wav_rec_stop(GFWavRecorder *r);
void     gf_wav_rec_clear(GFWavRecorder *r);
bool     gf_wav_rec_is_recording(const GFWavRecorder *r);
uint32_t gf_wav_rec_frames(const GFWavRecorder *r);
float    gf_wav_rec_seconds(const GFWavRecorder *r);

/* Real-time audio thread tap: 100% lock-free & allocation-free */
void     gf_wav_rec_capture_sample(GFWavRecorder *r, float l, float r_ch);

/* Control-thread RIFF/WAVE builders (native file export & Web Blob download) */
uint8_t *gf_wav_rec_build_wav_bytes(const GFWavRecorder *r, size_t *out_size);
bool     gf_wav_rec_save_file(const GFWavRecorder *r, const char *path);

#endif
