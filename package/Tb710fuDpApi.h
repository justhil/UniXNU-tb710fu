/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * Public C interface between TB710FU DisplayPort controller (Tb710fuOtg) and
 * native macOS external framebuffer driver (Tb710fuExternalDisplay).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TB710FU_DP_MAX_MODES 16u

typedef struct Tb710fuDpTiming {
    uint32_t pixel_clock_khz;
    uint16_t h_active;
    uint16_t h_blank;
    uint16_t h_front_porch;
    uint16_t h_sync_width;
    uint16_t v_active;
    uint16_t v_blank;
    uint16_t v_front_porch;
    uint16_t v_sync_width;
    uint16_t refresh_hz;
    uint8_t  h_sync_neg;
    uint8_t  v_sync_neg;
    uint8_t  preferred;
    uint8_t  pad;
} Tb710fuDpTiming;

typedef void (*Tb710fuDpHotplugCb)(bool plug, void *ctx);
typedef void (*Tb710fuDpRefFn)(void *ctx);

#ifdef __cplusplus
extern "C" {
#endif

void     tb710fu_dp_set_hotplug_cb(Tb710fuDpHotplugCb cb, void *ctx,
                                   Tb710fuDpRefFn retain_fn, Tb710fuDpRefFn release_fn);
void     tb710fu_dp_clear_hotplug_cb(void *ctx);
uint64_t tb710fu_dp_hotplug_token(void *ctx, bool plug);
bool     tb710fu_dp_hotplug_token_current(void *ctx, uint64_t token);
bool     tb710fu_dp_is_connected(void);
uint32_t tb710fu_dp_max_pclk_khz(void);
unsigned tb710fu_dp_get_modes(Tb710fuDpTiming *out, unsigned cap);
bool     tb710fu_dp_get_active_mode(Tb710fuDpTiming *out);
unsigned tb710fu_dp_get_edid(uint8_t *out, unsigned cap);
void     tb710fu_dp_get_identity(char mfg[4], uint16_t *product_id,
                                 uint8_t *width_cm, uint8_t *height_cm, char name[16]);

/* Defer OUT to the DP worker: the caller can already own the IOMFB command gate. */
void     tb710fu_dp_stream_fault(int error);
bool     tb710fu_dp_dpu_start(const Tb710fuDpTiming *mode, uint32_t iova,
                              uint32_t stride, bool solid_black);
bool     tb710fu_dp_dpu_flip(uint32_t iova, uint32_t stride, uint32_t width, uint32_t height,
                             bool solid_black);
bool     tb710fu_dp_dpu_stop(void);
bool     tb710fu_dp_dpu_is_active(void);
bool     tb710fu_dp_dpu_flush_pending(void);
uint32_t tb710fu_dp_dpu_frame_count(void);
bool     tb710fu_dp_set_sink_power(bool on);

void     tb710fu_ext_vblank_register(void (*cb)(uint64_t absTime, uint64_t contTime, void *ctx), void *ctx);
void     tb710fu_ext_vblank_enable(bool on);
uint32_t tb710fu_ext_vblank_count(void);
void     tb710fu_ext_display_stats(uint32_t out[23]);
void     tb710fu_ext_display_publish_dt(void);
bool     tb710fu_ext_display_is_registered(void);
void     tb710fu_gop_note_ext_hotplug(void);

#if defined(__APPLE__)
#define TB710FU_WEAK_IMPORT __attribute__((weak_import))
#else
#define TB710FU_WEAK_IMPORT __attribute__((weak))
#endif

void     tb710fu_crash_mark(const char *tag) TB710FU_WEAK_IMPORT;
size_t   tb710fu_crash_ring_copy(char *out, size_t cap, int live) TB710FU_WEAK_IMPORT;

#ifdef __cplusplus
}

/* 26C5035r reuses the layer-disable bits for completion after validateSwap.
 * Remember the accepted source instead of decoding those mutable bits twice.
 * The IOMFB queue owns both pointers through completion; never retain them here. */
template <class Request, class Surface>
struct Tb710fuDpValidatedSwaps {
    enum class Source { Invalid, Layer, Fill };
    struct Entry {
        const Request *request;
        const Surface *surface;
        uint32_t fillArgb;

        Source sourceFor(const Surface *current) const {
            if (!request || current != surface) return Source::Invalid;
            return surface ? Source::Layer : Source::Fill;
        }
    };
    Entry entries[16];

    const Entry *find(const Request *request) const {
        if (!request) return nullptr;
        for (const auto &entry : entries) if (entry.request == request) return &entry;
        return nullptr;
    }
    bool accept(const Request *request, const Surface *surface, uint32_t background) {
        if (!request) return false;
        const uint32_t fill = surface ? 0u : (background | 0xff000000u);
        if (const auto *entry = find(request))
            return entry->surface == surface && entry->fillArgb == fill;
        for (auto &entry : entries) {
            if (!entry.request) {
                entry = {request, surface, fill};
                return true;
            }
        }
        return false;
    }
    void forget(const Request *request) {
        for (auto &entry : entries) if (entry.request == request) entry = {};
    }
    void clear() {
        for (auto &entry : entries) entry = {};
    }
};

/* One outstanding flip on the IOMFB workloop. A returned swap is not evidence
 * that CTL_4 has latched it. Pin both slots until latch or a confirmed stop. */
struct Tb710fuDpPresentation {
    int shown, pending;
    uint32_t frame;
    uint64_t startAbs;

    void reset() { shown = pending = -1; }
    bool submit(int slot, uint32_t iova, uint32_t stride, uint32_t w, uint32_t h,
                bool black, uint64_t now) {
        if (!tb710fu_dp_dpu_flip(iova, stride, w, h, black)) return false;
        pending = slot;
        frame = tb710fu_dp_dpu_frame_count();
        startAbs = now;
        return true;
    }
    bool latch(uint32_t current, bool flushPending) {
        if (flushPending || current == frame) return false;
        shown = pending;
        pending = -1;
        return true;
    }
};
#endif
