/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * TB710FU (SM8650) DPU 10.0 INTF_0 -> mdss_dp0 live mirror scanout pipeline.
 *
 * Uses strictly non-overlapping DPU blocks from the internal 4-pipe dual-DSI panel
 * (verified against Linux mainline dpu_10_0_sm8650.h, dpu_hw_ctl.c, dpu_hw_intf.c):
 *   Internal 4-pipe panel: LM_0..3 (0x44000..0x47000), PP_0..3 (0x69000..0x6c000),
 *                          INTF_1/2 (0x35000/0x36000), SSPP_VIG0..3 (0x4000..0xa000), CTL_0..3.
 *   External DP0:          CTL_4 (0x19000), LM_4 (0x48000), PP_4 (0x6d000, mux=4),
 *                          INTF_0 (0x34000), SSPP_DMA2 (0x28000).
 *
 * start() also scans CTL_0..5 live ownership and refuses to touch any block claimed
 * by the internal display so DP hotplug can never disturb internal scanout.
 */
#pragma once

#include <pexpert/pexpert.h>

typedef void (*Tb710fuDpFlipFn)(uint32_t iova, uint32_t stride, uint32_t fw, uint32_t fh,
                                bool ubwc, uint32_t uPixOff, uint32_t uPixPitch,
                                uint32_t uFlagPitch, uint32_t uCtrl);
extern "C" void tb710fu_dpu_set_dp_mirror(Tb710fuDpFlipFn fn) __attribute__((weak_import));

namespace DpScanout {

constexpr uint64_t kDpuBase  = 0x0ae01000ULL;
constexpr uint32_t kDpuBytes = 0x8f000u;

/* Non-overlapping SM8650 DPU 10.0 block offsets (from dpu_10_0_sm8650.h) */
constexpr uint32_t kSsppVig0  = 0x04000u;
constexpr uint32_t kSsppDma0  = 0x24000u;
constexpr uint32_t kSsppDma2  = 0x28000u;
constexpr uint32_t kCtl0      = 0x15000u;
constexpr uint32_t kCtl4      = 0x19000u;
constexpr uint32_t kIntf0     = 0x34000u;
constexpr uint32_t kLm0       = 0x44000u;
constexpr uint32_t kLm4       = 0x48000u;
constexpr uint32_t kPp4MuxIdx = 4u;       /* PINGPONG_4 (0x6d000) -> INTF_0 */

/* SSPP registers */
constexpr uint32_t kSsppSrcSize      = 0x000u;
constexpr uint32_t kSsppSrcImgSize   = 0x004u;
constexpr uint32_t kSsppSrcXy        = 0x008u;
constexpr uint32_t kSsppOutSize      = 0x00cu;
constexpr uint32_t kSsppOutXy        = 0x010u;
constexpr uint32_t kSsppSrc0Addr     = 0x014u;
constexpr uint32_t kSsppSrc2Addr     = 0x01cu;
constexpr uint32_t kSsppSrcYstride0  = 0x024u;
constexpr uint32_t kSsppSrcYstride1  = 0x028u;
constexpr uint32_t kSsppSrcFormat    = 0x030u;
constexpr uint32_t kSsppUnpackPat    = 0x034u;
constexpr uint32_t kSsppSrcOpMode    = 0x038u;
constexpr uint32_t kSsppUbwcCtrl     = 0x044u;
constexpr uint32_t kSsppErrStatus    = 0x138u;

/* Layer Mixer registers */
constexpr uint32_t kLmOpMode         = 0x000u;
constexpr uint32_t kLmOutSize        = 0x004u;
constexpr uint32_t kLmBorderColor0   = 0x008u;
constexpr uint32_t kLmBorderColor1   = 0x010u;
constexpr uint32_t kLmBlend0Op       = 0x020u;
constexpr uint32_t kLmBlend0ConstAlp = 0x024u;

/* CTL registers (verified against mainline dpu_hw_ctl.c for DPU >= 9.0 / 10.0, LM_4) */
constexpr uint32_t kCtlLayer4        = 0x010u; /* CTL_LAYER(LM_4)      = 0x000 + 4*4 */
constexpr uint32_t kCtlTop           = 0x014u;
constexpr uint32_t kCtlFlush         = 0x018u;
constexpr uint32_t kCtlStart         = 0x01cu;
constexpr uint32_t kCtlLayer4Ext     = 0x050u; /* CTL_LAYER_EXT(LM_4)  = 0x040 + 4*4 */
constexpr uint32_t kCtlLayer4Ext2    = 0x080u; /* CTL_LAYER_EXT2(LM_4) = 0x070 + 4*4 */
constexpr uint32_t kCtlLayer4Ext3    = 0x0b0u; /* CTL_LAYER_EXT3(LM_4) = 0x0a0 + 4*4 */
constexpr uint32_t kCtlLayer4Ext4    = 0x0c8u; /* CTL_LAYER_EXT4(LM_4) = 0x0b8 + 4*4 */
constexpr uint32_t kCtlIntfActive    = 0x0f4u;
constexpr uint32_t kCtlFetchPipeAct  = 0x0fcu;
constexpr uint32_t kCtlIntfFlush     = 0x110u;
constexpr uint32_t kCtlPeriphFlush   = 0x128u;
constexpr uint32_t kCtlPipeActive    = 0x12cu;
constexpr uint32_t kCtlLayerActive   = 0x130u;

constexpr uint32_t kCtlTopDefaultGrp = 0xfu << 28; /* CTL_DEFAULT_GROUP_ID << 28 */
constexpr uint32_t kCtlBorderOut     = 1u << 24;   /* CTL_MIXER_BORDER_OUT */
constexpr uint32_t kCtlFlushLm4      = 1u << 10;   /* LM_4 */
constexpr uint32_t kCtlFlushCtl      = 1u << 17;
constexpr uint32_t kCtlFlushDma2     = 1u << 24;   /* SSPP_DMA2 */
constexpr uint32_t kCtlFlushPeriph   = 1u << 30;   /* PERIPH_IDX (DPU >= 7.0) */
constexpr uint32_t kCtlFlushIntf     = 1u << 31;   /* INTF_IDX */
constexpr uint32_t kCtlFlushMask     = kCtlFlushDma2 | kCtlFlushLm4 | kCtlFlushCtl |
                                       kCtlFlushPeriph | kCtlFlushIntf;
constexpr uint32_t kFetchBitDma2     = 1u << 2;    /* fetch_tbl[SSPP_DMA2] = 2 */
constexpr uint32_t kLayerBitLm4      = 1u << 4;    /* lm_tbl[LM_4] = 4 */

/* INTF_0 registers (verified against mainline dpu_hw_intf.c) */
constexpr uint32_t kIntfTimingEn     = 0x000u;
constexpr uint32_t kIntfConfig       = 0x004u;
constexpr uint32_t kIntfHsyncCtl     = 0x008u;
constexpr uint32_t kIntfVsyncPerF0   = 0x00cu;
constexpr uint32_t kIntfVsyncPwF0    = 0x014u;
constexpr uint32_t kIntfDispVStartF0 = 0x01cu;
constexpr uint32_t kIntfDispVEndF0   = 0x024u;
constexpr uint32_t kIntfActVStartF0  = 0x02cu;
constexpr uint32_t kIntfActVEndF0    = 0x034u;
constexpr uint32_t kIntfDispHctl     = 0x03cu;
constexpr uint32_t kIntfActHctl      = 0x040u;
constexpr uint32_t kIntfBorderColor  = 0x044u;
constexpr uint32_t kIntfUnderflowClr = 0x048u;
constexpr uint32_t kIntfHsyncSkew    = 0x04cu;
constexpr uint32_t kIntfPolarityCtl  = 0x050u;
constexpr uint32_t kIntfConfig2      = 0x060u;
constexpr uint32_t kIntfDispDataHctl = 0x064u;
constexpr uint32_t kIntfActDataHctl  = 0x068u;
constexpr uint32_t kIntfPanelFormat  = 0x090u;
constexpr uint32_t kIntfFrameLineEn  = 0x0a8u;
constexpr uint32_t kIntfFrameCount   = 0x0acu;
constexpr uint32_t kIntfMux          = 0x25cu;
constexpr uint32_t kIntfCfgActiveH   = 1u << 29;
constexpr uint32_t kIntfCfgActiveV   = 1u << 30;
constexpr uint32_t kIntfCfg2DataHctl = 1u << 4;
constexpr uint32_t kIntfFmtRgb888    = 0x213fu; /* BPC8 RGB | 0x21 << 8 per dpu_hw_intf.c */

struct State {
    MmioRegion dpu;
    bool mapped;
    volatile uint32_t active;
    uint32_t fbW;
    uint32_t fbH;
    uint32_t fbStride;
    uint64_t fbPhys;
    uint32_t outW;
    uint32_t outH;
    uint32_t srcFmt;
    uint32_t unpackPat;
    uint32_t vigOpMode;
    uint32_t vigUbwcCtrl;
    uint32_t dma2Errs;
    uint32_t ownerGuardMask; /* bit0=ctl4 busy, bit1=lm4 busy, bit2=dma2 busy, bit3=pp4 busy */
    uint32_t panelCtlMask;   /* bitmask of CTL_0..5 with active INTF_1/2 */
    volatile uint32_t liveFlips;
    volatile uint32_t inFlip;
};

static State gScanout = {};

static inline uint32_t rd(uint32_t off) { return gScanout.dpu.va[off / 4u]; }
static inline void wr(uint32_t off, uint32_t v) { gScanout.dpu.va[off / 4u] = v; barrier(); }

static inline uint32_t swapRBUnpack(uint32_t pat) {
    const uint32_t b0 = pat & 0xffu;
    const uint32_t b2 = (pat >> 16) & 0xffu;
    return (pat & 0xff00ff00u) | (b2) | (b0 << 16);
}

static bool ensureMapped() {
    if (gScanout.mapped) return true;
    if (!mapMmio(gScanout.dpu, kDpuBase, kDpuBytes)) return false;
    gScanout.mapped = true;
    return true;
}

static uint32_t frameCount() {
    if (!gScanout.mapped || !__atomic_load_n(&gScanout.active, __ATOMIC_ACQUIRE)) return 0u;
    return rd(kIntf0 + kIntfFrameCount);
}

static void programCrop(uint32_t fbW, uint32_t fbH, uint32_t outW, uint32_t outH) {
    const uint32_t copyW = (fbW < outW) ? fbW : outW;
    const uint32_t copyH = (fbH < outH) ? fbH : outH;
    const uint32_t srcX = (fbW > copyW) ? ((fbW - copyW) / 2u) : 0u;
    const uint32_t srcY = (fbH > copyH) ? ((fbH - copyH) / 2u) : 0u;
    const uint32_t outX = (outW > copyW) ? ((outW - copyW) / 2u) : 0u;
    const uint32_t outY = (outH > copyH) ? ((outH - copyH) / 2u) : 0u;
    wr(kSsppDma2 + kSsppSrcSize, (copyH << 16) | copyW);
    wr(kSsppDma2 + kSsppSrcImgSize, (fbH << 16) | fbW);
    wr(kSsppDma2 + kSsppSrcXy, (srcY << 16) | srcX);
    wr(kSsppDma2 + kSsppOutSize, (copyH << 16) | copyW);
    wr(kSsppDma2 + kSsppOutXy, (outY << 16) | outX);
}

static void onLiveFrame(uint32_t iova, uint32_t stride, uint32_t fw, uint32_t fh,
                        bool ubwc, uint32_t uPixOff, uint32_t uPixPitch,
                        uint32_t uFlagPitch, uint32_t uCtrl) {
    if (!__atomic_load_n(&gScanout.active, __ATOMIC_SEQ_CST)) return;
    __atomic_fetch_add(&gScanout.inFlip, 1u, __ATOMIC_SEQ_CST);
    if (!__atomic_load_n(&gScanout.active, __ATOMIC_SEQ_CST) || !gScanout.mapped || !iova || !fw || !fh) {
        __atomic_fetch_sub(&gScanout.inFlip, 1u, __ATOMIC_SEQ_CST);
        return;
    }
    const uint32_t err = rd(kSsppDma2 + kSsppErrStatus);
    if (err) {
        gScanout.dma2Errs++;
        wr(kSsppDma2 + kSsppErrStatus, 1u << 31);
    }
    if (fw != gScanout.fbW || fh != gScanout.fbH) {
        gScanout.fbW = fw;
        gScanout.fbH = fh;
        programCrop(fw, fh, gScanout.outW, gScanout.outH);
    }
    if (ubwc) {
        wr(kSsppDma2 + kSsppSrc0Addr, iova + uPixOff);
        wr(kSsppDma2 + kSsppSrc2Addr, iova);
        wr(kSsppDma2 + kSsppSrcYstride0, (rd(kSsppDma2 + kSsppSrcYstride0) & 0xffff0000u) | (uPixPitch & 0xffffu));
        wr(kSsppDma2 + kSsppSrcYstride1, (rd(kSsppDma2 + kSsppSrcYstride1) & 0xffff0000u) | (uFlagPitch & 0xffffu));
        wr(kSsppDma2 + kSsppSrcFormat, (gScanout.srcFmt & ~(3u << 30)) | (2u << 30));
        wr(kSsppDma2 + kSsppUnpackPat, swapRBUnpack(gScanout.unpackPat));
        wr(kSsppDma2 + kSsppSrcOpMode, gScanout.vigOpMode | 1u);
        wr(kSsppDma2 + kSsppUbwcCtrl, uCtrl ? uCtrl : gScanout.vigUbwcCtrl);
    } else {
        wr(kSsppDma2 + kSsppSrc2Addr, 0u);
        wr(kSsppDma2 + kSsppSrc0Addr, iova);
        wr(kSsppDma2 + kSsppSrcYstride0, (rd(kSsppDma2 + kSsppSrcYstride0) & 0xffff0000u) | (stride & 0xffffu));
        wr(kSsppDma2 + kSsppSrcFormat, gScanout.srcFmt & ~(3u << 30));
        wr(kSsppDma2 + kSsppUnpackPat, gScanout.unpackPat);
        wr(kSsppDma2 + kSsppSrcOpMode, gScanout.vigOpMode);
        wr(kSsppDma2 + kSsppUbwcCtrl, gScanout.vigUbwcCtrl);
    }
    wr(kCtl4 + kCtlFlush, kCtlFlushDma2 | kCtlFlushLm4 | kCtlFlushCtl);
    gScanout.fbStride = stride;
    gScanout.fbPhys = iova;
    __atomic_fetch_add(&gScanout.liveFlips, 1u, __ATOMIC_RELAXED);
    __atomic_fetch_sub(&gScanout.inFlip, 1u, __ATOMIC_SEQ_CST);
}

static uint32_t checkOwnership() {
    uint32_t panelMask = 0u;
    uint32_t busy = 0u;
    for (uint32_t c = 0; c < 6u; ++c) {
        const uint32_t base = kCtl0 + c * 0x1000u;
        const uint32_t intfAct = rd(base + kCtlIntfActive);
        if (!intfAct) continue;
        if (intfAct & 0x06u) panelMask |= (1u << c); /* INTF_1 or INTF_2 (internal dual-DSI) */
        if (c == 4u && (intfAct & ~0x01u)) busy |= 1u;
        if (c != 4u) {
            if (rd(base + kCtlFetchPipeAct) & kFetchBitDma2) busy |= 4u;
            if (rd(base + kCtlLayerActive) & kLayerBitLm4) busy |= 2u;
            if (rd(base + kCtlLayer4) & ~kCtlBorderOut) busy |= 2u;
            if (rd(base + kCtlLayer4Ext) || rd(base + kCtlLayer4Ext2) ||
                rd(base + kCtlLayer4Ext3) || rd(base + kCtlLayer4Ext4)) {
                busy |= 2u;
            }
        }
    }
    if ((rd(0x35000u + kIntfMux) & 0x7u) == kPp4MuxIdx ||
        (rd(0x36000u + kIntfMux) & 0x7u) == kPp4MuxIdx) {
        busy |= 8u;
    }
    gScanout.panelCtlMask = panelMask;
    gScanout.ownerGuardMask = busy;
    return busy;
}

static void stop() {
    if (tb710fu_dpu_set_dp_mirror) tb710fu_dpu_set_dp_mirror(nullptr);
    __atomic_store_n(&gScanout.active, 0u, __ATOMIC_SEQ_CST);
    for (unsigned i = 0; i < 500u && __atomic_load_n(&gScanout.inFlip, __ATOMIC_SEQ_CST) != 0u; ++i) {
        IODelay(20);
    }
    if (!gScanout.mapped) return;

    wr(kIntf0 + kIntfFrameLineEn, 0u);
    wr(kIntf0 + kIntfTimingEn, 0u);
    wr(kCtl4 + kCtlLayer4, 0u);
    wr(kCtl4 + kCtlLayer4Ext, 0u);
    wr(kCtl4 + kCtlLayer4Ext2, 0u);
    wr(kCtl4 + kCtlLayer4Ext3, 0u);
    wr(kCtl4 + kCtlLayer4Ext4, 0u);
    wr(kCtl4 + kCtlFetchPipeAct, 0u);
    wr(kCtl4 + kCtlPipeActive, 0u);
    wr(kCtl4 + kCtlLayerActive, 0u);
    wr(kCtl4 + kCtlIntfActive, 0u);
    wr(kCtl4 + kCtlIntfFlush, 1u << 0);
    wr(kCtl4 + kCtlPeriphFlush, 1u << 0);
    wr(kCtl4 + kCtlFlush, kCtlFlushMask);
    IODelay(2000);
}

static bool start(uint32_t hActive, uint32_t hBlank, uint32_t hFront, uint32_t hSync,
                  uint32_t vActive, uint32_t vBlank, uint32_t vFront, uint32_t vSync,
                  bool hSyncNeg, bool vSyncNeg) {
    if (hActive < 640u || vActive < 480u) return false;
    if (!ensureMapped()) return false;

    const uint32_t busy = checkOwnership();
    if (busy != 0u) {
        printf("TB710FU DP Scanout: ABORT DPU collision guard=0x%x panelCtl=0x%x\n",
               busy, gScanout.panelCtlMask);
        return false;
    }

    PE_Video video = {};
    if (PE_current_console(&video) != 0 || !video.v_baseAddr || !video.v_rowBytes ||
        !video.v_width || !video.v_height) {
        return false;
    }

    const uint32_t fbW = (uint32_t)video.v_width;
    const uint32_t fbH = (uint32_t)video.v_height;
    const uint32_t fbStride = (uint32_t)video.v_rowBytes;
    const uint64_t fbPhys = (uint64_t)video.v_baseAddr;

    wr(kIntf0 + kIntfTimingEn, 0u);
    IODelay(1000);

    /* Inherit linear pixel format & unpack pattern from active internal pipe */
    uint32_t srcFmt = rd(kSsppVig0 + kSsppSrcFormat) & ~(3u << 30);
    uint32_t unpackPat = rd(kSsppVig0 + kSsppUnpackPat);
    uint32_t vigOpMode = rd(kSsppVig0 + kSsppSrcOpMode) & ~1u;
    uint32_t vigUbwcCtrl = rd(kSsppVig0 + kSsppUbwcCtrl);
    if (srcFmt == 0u) {
        srcFmt = rd(kSsppDma0 + kSsppSrcFormat) & ~(3u << 30);
        unpackPat = rd(kSsppDma0 + kSsppUnpackPat);
        vigOpMode = rd(kSsppDma0 + kSsppSrcOpMode) & ~1u;
        vigUbwcCtrl = rd(kSsppDma0 + kSsppUbwcCtrl);
    }
    if (srcFmt == 0u) {
        srcFmt = 0x000237ffu;   /* BGRA8888 linear fallback */
        unpackPat = 0x03020100u;
    }

    /* 1. Program SSPP_DMA2 (boot console fallback until first live mirror flip) */
    programCrop(fbW, fbH, hActive, vActive);
    wr(kSsppDma2 + kSsppSrc0Addr, (uint32_t)(fbPhys & 0xffffffffULL));
    wr(kSsppDma2 + kSsppSrc2Addr, 0u);
    wr(kSsppDma2 + kSsppSrcYstride0, fbStride);
    wr(kSsppDma2 + kSsppSrcYstride1, 0u);
    wr(kSsppDma2 + kSsppSrcFormat, srcFmt);
    wr(kSsppDma2 + kSsppUnpackPat, unpackPat);
    wr(kSsppDma2 + kSsppSrcOpMode, vigOpMode);
    wr(kSsppDma2 + kSsppUbwcCtrl, vigUbwcCtrl);

    /* 2. Program LM_4 (dedicated external DP mixer, zero DSPP overlap with internal 4-pipe panel) */
    uint32_t blendOp = rd(kLm0 + kLmBlend0Op);
    uint32_t blendAlp = rd(kLm0 + kLmBlend0ConstAlp);
    if (blendOp == 0u) {
        blendOp = 0x00000100u; /* opaque FG const alpha */
        blendAlp = 0x00ff00ffu;
    }
    wr(kLm4 + kLmOpMode, 0u);
    wr(kLm4 + kLmOutSize, (vActive << 16) | hActive);
    wr(kLm4 + kLmBorderColor0, 0u);
    wr(kLm4 + kLmBorderColor1, 0u);
    wr(kLm4 + kLmBlend0Op, blendOp);
    wr(kLm4 + kLmBlend0ConstAlp, blendAlp);

    /* 3. Program INTF_0 timing engine matching mainline dpu_hw_intf.c (dp_intf=true):
     *    - INTF_MUX = 4 binds PINGPONG_4 -> INTF_0
     *    - display_v_start/end shift by hStart / -hFront
     *    - ACTIVE_H/V window and ACTIVE_H/V_EN set
     *    - INTF_PANEL_FORMAT = RGB888 (0x213f)
     *    - INTF_CONFIG2 = DATA_HCTL_EN + DISPLAY_DATA_HCTL (DPU >= 5.0)
     *    - INTF_FRAME_LINE_COUNT_EN = 0x3 */
    const uint32_t hTotal = hActive + hBlank;
    const uint32_t vTotal = vActive + vBlank;
    const uint32_t hBack = (hBlank > hFront + hSync) ? (hBlank - hFront - hSync) : 16u;
    const uint32_t vBack = (vBlank > vFront + vSync) ? (vBlank - vFront - vSync) : 4u;
    const uint32_t hStart = hSync + hBack;
    const uint32_t vStart = vSync + vBack;
    const uint32_t dispVStart = vStart * hTotal + hStart;
    const uint32_t dispVEnd = (vStart + vActive) * hTotal - 1u - hFront;
    const uint32_t dispHctl = ((hStart + hActive - 1u) << 16) | hStart;

    wr(kIntf0 + kIntfMux, (rd(kIntf0 + kIntfMux) & ~0xfu) | kPp4MuxIdx); /* PP_4 -> INTF_0 */
    wr(kIntf0 + kIntfHsyncCtl, (hTotal << 16) | hSync);
    wr(kIntf0 + kIntfVsyncPerF0, vTotal * hTotal);
    wr(kIntf0 + kIntfVsyncPwF0, vSync * hTotal);
    wr(kIntf0 + kIntfDispHctl, dispHctl);
    wr(kIntf0 + kIntfDispVStartF0, dispVStart);
    wr(kIntf0 + kIntfDispVEndF0, dispVEnd);
    wr(kIntf0 + kIntfActHctl, dispHctl);
    wr(kIntf0 + kIntfActVStartF0, dispVStart);
    wr(kIntf0 + kIntfActVEndF0, dispVEnd);
    wr(kIntf0 + kIntfBorderColor, 0u);
    wr(kIntf0 + kIntfUnderflowClr, 0u);
    wr(kIntf0 + kIntfHsyncSkew, 0u);
    wr(kIntf0 + kIntfPolarityCtl, (hSyncNeg ? 1u : 0u) | (vSyncNeg ? 2u : 0u));
    wr(kIntf0 + kIntfFrameLineEn, 3u);
    wr(kIntf0 + kIntfConfig, (rd(kIntf0 + kIntfConfig) & ~(kIntfCfgActiveH | kIntfCfgActiveV)) |
                             kIntfCfgActiveH | kIntfCfgActiveV);
    wr(kIntf0 + kIntfPanelFormat, kIntfFmtRgb888);
    wr(kIntf0 + kIntfConfig2, kIntfCfg2DataHctl);
    wr(kIntf0 + kIntfDispDataHctl, dispHctl);
    wr(kIntf0 + kIntfActDataHctl, 0u);

    /* 4. Bind SSPP_DMA2 -> LM_4 DPU_STAGE_0 (mix_ext=2 in CTL_LAYER_EXT2(LM_4)[3:0]),
     *    set DPU 10.0 active registers (FETCH_PIPE_ACTIVE, PIPE_ACTIVE, LAYER_ACTIVE)
     *    and flush INTF_0 + PERIPH_0 + LM_4 + DMA2 + CTL_4. */
    wr(kCtl4 + kCtlTop, kCtlTopDefaultGrp);
    wr(kCtl4 + kCtlLayer4, kCtlBorderOut);
    wr(kCtl4 + kCtlLayer4Ext, 0u);
    wr(kCtl4 + kCtlLayer4Ext2, 2u);            /* SSPP_DMA2 on DPU_STAGE_0 (mix_ext = 2) */
    wr(kCtl4 + kCtlLayer4Ext3, 0u);
    wr(kCtl4 + kCtlLayer4Ext4, 0u);
    wr(kCtl4 + kCtlFetchPipeAct, kFetchBitDma2);
    wr(kCtl4 + kCtlPipeActive, kFetchBitDma2);
    wr(kCtl4 + kCtlLayerActive, kLayerBitLm4);
    wr(kCtl4 + kCtlIntfActive, 1u << 0);       /* INTF_0 active */
    wr(kCtl4 + kCtlIntfFlush, 1u << 0);        /* INTF_0 flush */
    wr(kCtl4 + kCtlPeriphFlush, 1u << 0);      /* DP0 peripheral flush (DPU >= 7.0) */
    wr(kCtl4 + kCtlFlush, kCtlFlushMask);
    wr(kCtl4 + kCtlStart, 1u);

    /* 5. Enable INTF_0 timing engine */
    wr(kIntf0 + kIntfTimingEn, 1u);

    gScanout.fbW = fbW;
    gScanout.fbH = fbH;
    gScanout.fbStride = fbStride;
    gScanout.fbPhys = fbPhys;
    gScanout.outW = hActive;
    gScanout.outH = vActive;
    gScanout.srcFmt = srcFmt;
    gScanout.unpackPat = unpackPat;
    gScanout.vigOpMode = vigOpMode;
    gScanout.vigUbwcCtrl = vigUbwcCtrl;
    gScanout.dma2Errs = 0u;
    __atomic_store_n(&gScanout.liveFlips, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&gScanout.active, 1u, __ATOMIC_RELEASE);

    if (tb710fu_dpu_set_dp_mirror) tb710fu_dpu_set_dp_mirror(&onLiveFrame);

    printf("TB710FU DP Scanout: CTL_4/LM_4/PP_4/INTF_0 active %ux%u <- fb %ux%u (pa=0x%llx fmt=0x%08x pctl=0x%x)\n",
           hActive, vActive, fbW, fbH, (unsigned long long)fbPhys, srcFmt, gScanout.panelCtlMask);
    return true;
}

} // namespace DpScanout
