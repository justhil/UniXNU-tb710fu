/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * TB710FU (SM8650) USB-C DisplayPort Alt-Mode controller driver (mdss_dp0 @ 0x0af54000).
 *
 * Supports both:
 *   - 2-lane USB3+DP Combo Docks (HDMI/DP hubs, Pin D/F, mux=3)
 *   - 4-lane DP-only Direct Cables (USB-C to DP / USB-C monitors, Pin C/E, mux=2)
 *
 * Exports real multi-block EDID, filtered monitor modes, SM8650 single-pixel and widebus
 * DP stream programming, mode-switch link retrain (for HDMI dock bridges), and
 * hotplug notifications to the native macOS external display driver
 * (Tb710fuExternalDisplay under /arm-io/dispext0).
 */
#pragma once

#include "../Tb710fuDpApi.h"
#include "Tb710fuWcd939x.h"
#include "Tb710fuDpPhy.h"
#include "Tb710fuDpScanout.h"

namespace DpCtrl {

constexpr uint64_t kDpBase = 0x0af54000ULL;
constexpr uint32_t kDpBytes = 0x4000u;

/* Sub-block offsets within 0x0af54000 */
constexpr uint32_t kAhb  = 0x0000u;
constexpr uint32_t kAux  = 0x0200u;
constexpr uint32_t kLink = 0x1000u;
constexpr uint32_t kP0   = 0x2000u;

/* AHB registers */
constexpr uint32_t kRegHwVersion   = 0x00u;
constexpr uint32_t kRegSwReset     = 0x10u;
constexpr uint32_t kRegPhyCtrl     = 0x14u;
constexpr uint32_t kRegClkCtrl     = 0x18u;
constexpr uint32_t kRegClkActive   = 0x1cu;
constexpr uint32_t kRegIntrStatus  = 0x20u;
constexpr uint32_t kRegIntrStatus2 = 0x24u;

/* AUX registers (relative to kAux) */
constexpr uint32_t kRegAuxCtrl      = 0x30u;
constexpr uint32_t kRegAuxData      = 0x34u;
constexpr uint32_t kRegAuxTransCtrl = 0x38u;
constexpr uint32_t kRegTimeoutCount = 0x3cu;
constexpr uint32_t kRegAuxLimits    = 0x40u;
constexpr uint32_t kRegAuxStatus    = 0x44u;
constexpr uint32_t kRegAuxPhyIntClr = 0x4cu;
constexpr uint32_t kRegAuxPhyIntSt  = 0xbcu;

/* Link registers (relative to kLink) */
constexpr uint32_t kRegMainlinkCtrl   = 0x00u;
constexpr uint32_t kRegStateCtrl      = 0x04u;
constexpr uint32_t kRegConfigCtrl     = 0x08u;
constexpr uint32_t kRegSwMvid         = 0x10u;
constexpr uint32_t kRegSwNvid         = 0x18u;
constexpr uint32_t kRegTotalHorVer    = 0x1cu;
constexpr uint32_t kRegStartHorVer    = 0x20u;
constexpr uint32_t kRegSyncWidthPol   = 0x24u;
constexpr uint32_t kRegActiveHorVer   = 0x28u;
constexpr uint32_t kRegMisc1Misc0     = 0x2cu;
constexpr uint32_t kRegValidBoundary  = 0x30u;
constexpr uint32_t kRegValidBoundary2 = 0x34u;
constexpr uint32_t kRegLaneMapping    = 0x38u;
constexpr uint32_t kRegMainlinkReady  = 0x40u;
constexpr uint32_t kRegMainlinkLevels = 0x44u;
constexpr uint32_t kRegTu             = 0x4cu;
constexpr uint32_t kRegHbr2ScramReset = 0x54u; /* HBR2_COMPLIANCE_SCRAMBLER_RESET (0x2000 = 8192) */
constexpr uint32_t kRegMisrCtrl       = 0xd0u;
constexpr uint32_t kRegSrcCrcCtrl     = 0x15cu;
constexpr uint32_t kRegCompModeCtrl   = 0x180u;

/* P0 stream registers (relative to kP0) */
constexpr uint32_t kRegBistEnable      = 0x00u;
constexpr uint32_t kRegTimingEngineEn  = 0x10u; /* bit0=TPG timing, bit8=DPU pixel path */
constexpr uint32_t kRegIntfConfig      = 0x14u; /* bit4=DATABUS_WIDEN (widebus 2px/clk) */
constexpr uint32_t kRegIntfHsyncCtl    = 0x18u;
constexpr uint32_t kRegIntfVsyncPerF0  = 0x1cu;
constexpr uint32_t kRegIntfVsyncPerF1  = 0x20u;
constexpr uint32_t kRegIntfVsyncPwF0   = 0x24u;
constexpr uint32_t kRegIntfVsyncPwF1   = 0x28u;
constexpr uint32_t kRegIntfDispVStartF0 = 0x2cu;
constexpr uint32_t kRegIntfDispVStartF1 = 0x30u;
constexpr uint32_t kRegIntfDispVEndF0   = 0x34u;
constexpr uint32_t kRegIntfDispVEndF1   = 0x38u;
constexpr uint32_t kRegIntfActVStartF0  = 0x3cu;
constexpr uint32_t kRegIntfActVStartF1  = 0x40u;
constexpr uint32_t kRegIntfActVEndF0    = 0x44u;
constexpr uint32_t kRegIntfActVEndF1    = 0x48u;
constexpr uint32_t kRegIntfDispHctl     = 0x4cu;
constexpr uint32_t kRegIntfActHctl      = 0x50u;
constexpr uint32_t kRegIntfPolCtl       = 0x58u;
constexpr uint32_t kRegTpgMainCtrl      = 0x60u;
constexpr uint32_t kRegTpgVideoCfg      = 0x64u;
constexpr uint32_t kRegDscDto           = 0x7cu;
constexpr uint32_t kRegStreamCfg        = 0x88u;

/* INTR_STATUS bits */
constexpr uint32_t kIntrAuxDone   = 1u << 3;
constexpr uint32_t kIntrWrongAddr = 1u << 6;
constexpr uint32_t kIntrTimeout   = 1u << 9;
constexpr uint32_t kIntrNackDefer = 1u << 12;
constexpr uint32_t kIntrWrongCnt  = 1u << 15;
constexpr uint32_t kIntrI2cNack   = 1u << 18;
constexpr uint32_t kIntrI2cDefer  = 1u << 21;
constexpr uint32_t kIntrAuxErr    = 1u << 27;
constexpr uint32_t kIntrAuxAll    = kIntrAuxDone | kIntrWrongAddr | kIntrTimeout |
                                    kIntrNackDefer | kIntrWrongCnt | kIntrI2cNack |
                                    kIntrI2cDefer | kIntrAuxErr;

/* 32 MiB DPU SMMU slot limit fits 3840x2160x4 = 33,177,600 bytes (< 33,554,432) */
constexpr uint64_t kMaxFrameBytes = 32ull << 20;

struct State {
    MmioRegion dp;
    IOLock *lock;
    bool started;
    bool mapped;
    bool workPending;
    bool retrainReq;
    bool bistWanted;
    bool bistActive;
    bool disabled;
    bool dpuRestarting;
    int forceMode; /* 0=auto, 1/2=wide 1080/720p60, 3=1440p60, 4=off, 11/12=dock 1080/720p60 */
    int faultHold; /* Keep a failed output offline until a new cable or explicit retry. */
    uint32_t streamAttempt;
    uint32_t rollbacks;
    int rollbackReason;
    bool firstFrame;
    bool sinkSyncValid;

    /* AltMode state from PMIC GLINK */
    uint8_t port;
    uint8_t orientation; /* 0=normal, 1=reverse, 2=none */
    uint8_t muxCtrl;
    uint16_t svid;
    uint8_t pinAssignment;
    uint8_t hpdState;
    uint8_t hpdIrq;
    uint32_t altNotifyCount;

    /* Hardware & link state */
    uint32_t hwVersion;
    int stage; /* 0=idle, 1=aux, 2=dpcd, 3=edid, 4=trained, 5=streaming/bist, <0=error */
    int lastErr;
    uint8_t dpcd[16];
    uint32_t dpcdNotifyCount;
    uint8_t edidRaw[512];
    uint32_t edidLen;
    char mfg[4];
    uint16_t productId;
    uint8_t widthCm;
    uint8_t heightCm;
    char monitorName[16];

    Tb710fuDpTiming modes[TB710FU_DP_MAX_MODES];
    unsigned modeCount;
    Tb710fuDpTiming activeMode;
    Tb710fuDpTiming nativeMode;
    bool activeModeValid;

    uint32_t trainedRateMbps;
    uint32_t trainedLanes;
    uint8_t swingLvl;
    uint8_t preLvl;
    bool enhancedFraming;
    bool tps3Capable;
    bool isBranchConverter;
    uint32_t sinkMaxTmdsKhz;
    uint8_t sinkSync205;

    /* External display hotplug callback */
    Tb710fuDpHotplugCb hotplugCb;
    void *hotplugCtx;
    Tb710fuDpRefFn hotplugRetain;
    Tb710fuDpRefFn hotplugRelease;
    uint64_t hotplugSeq;
    bool hotplugNotifiedPlug;

    /* Live AUX & Link Training diagnostics */
    bool flipRevProbe;
    bool effectiveRev;
    bool autoFlipped;
    int lastAuxRc;
    uint32_t lastAuxInt;
    uint32_t lastAuxSt;
    uint32_t lastPhyAuxSt;
    uint8_t lastTrainSt[6];
    uint32_t lastMlReady;
    uint32_t lastLinkRateTry;
    uint32_t lastIntr2;
    uint32_t trainingAttempts, clockedResets, tps1Timeouts;
};

static State gDp = {};
static struct sysctl_oid gDpStatusOid;
static struct sysctl_oid gDpBistOid;
static struct sysctl_oid gDpRetrainOid;
static struct sysctl_oid gDpModeOid;
static struct sysctl_oid gDpPipeOid;
static struct sysctl_oid gDpPatternOid;
static struct sysctl_oid gDpDiagOid;

static inline uint32_t rd(uint32_t off) { return gDp.dp.va[off / 4u]; }
static inline void wr(uint32_t off, uint32_t v) { gDp.dp.va[off / 4u] = v; barrier(); }

static void auxClearHwIrq() {
    gDp.lastPhyAuxSt = DpPhy::clearAuxPhyIrq();
    const uint32_t st = rd(kAhb + kRegIntrStatus) & kIntrAuxAll;
    if (st) wr(kAhb + kRegIntrStatus, st << 1);
}

static void auxResetAndEnable() {
    wr(kAux + kRegAuxCtrl, 0x02u);
    IODelay(1100);
    wr(kAux + kRegAuxCtrl, 0x00u);
    wr(kAux + kRegTimeoutCount, 0xffffu);
    wr(kAux + kRegAuxLimits, 0xffffu);
    wr(kAux + kRegAuxCtrl, 0x01u);
    auxClearHwIrq();
}

static int auxTransferOnce(bool native, bool isRead, uint32_t addr, uint8_t *buf, uint32_t size,
                           bool noSendAddr, bool noSendStop) {
    if (!gDp.mapped || size == 0u || size > 16u) return -22;
    uint8_t hdr[4];
    hdr[0] = (uint8_t)(((addr >> 16) & 0x0fu) | (isRead ? 0x10u : 0x00u));
    hdr[1] = (uint8_t)((addr >> 8) & 0xffu);
    hdr[2] = (uint8_t)(addr & 0xffu);
    hdr[3] = (uint8_t)((size - 1u) & 0xffu);

    const uint32_t txLen = isRead ? 0u : size;
    for (uint32_t i = 0; i < 4u + txLen; ++i) {
        const uint8_t b = (i < 4u) ? hdr[i] : buf[i - 4u];
        uint32_t reg = ((uint32_t)b << 8) & 0xff00u;
        if (i == 0u) reg |= 0x80000000u;
        wr(kAux + kRegAuxData, reg);
    }

    wr(kAux + kRegAuxTransCtrl, 0u);
    auxClearHwIrq();

    uint32_t ctrl = 0x200u;
    if (!native) {
        ctrl |= 0x100u;
        if (noSendAddr) ctrl |= 0x400u;
        if (noSendStop) ctrl |= 0x800u;
    }
    wr(kAux + kRegAuxTransCtrl, ctrl);

    uint32_t st = 0u;
    uint32_t rawInt = 0u;
    for (unsigned i = 0; i < 500u; ++i) {
        rawInt = rd(kAhb + kRegIntrStatus);
        st = rawInt & kIntrAuxAll;
        if (st) break;
        IODelay(100);
    }
    gDp.lastAuxInt = rawInt;
    gDp.lastAuxSt = rd(kAux + kRegAuxStatus);
    gDp.lastPhyAuxSt = DpPhy::clearAuxPhyIrq();
    wr(kAux + kRegAuxTransCtrl, ctrl & ~0x200u);
    if (st) wr(kAhb + kRegIntrStatus, st << 1);

    if (!st || (st & kIntrTimeout)) { gDp.lastAuxRc = -60; return -60; }
    if (st & (kIntrAuxErr | kIntrWrongAddr | kIntrWrongCnt)) {
        auxClearHwIrq();
        gDp.lastAuxRc = -5;
        return -5;
    }
    if (st & (kIntrNackDefer | kIntrI2cDefer)) { gDp.lastAuxRc = -11; return -11; }
    if (st & kIntrI2cNack) { gDp.lastAuxRc = -6; return -6; }
    if (!(st & kIntrAuxDone)) { gDp.lastAuxRc = -5; return -5; }
    gDp.lastAuxRc = (int)size;

    if (isRead) {
        wr(kAux + kRegAuxData, 0x80000001u);
        (void)rd(kAux + kRegAuxData);
        for (uint32_t i = 0; i < size; ++i) {
            const uint32_t d = rd(kAux + kRegAuxData);
            buf[i] = (uint8_t)((d >> 8) & 0xffu);
        }
    }
    return (int)size;
}

static int auxDpcdRead(uint32_t addr, uint8_t *buf, uint32_t size) {
    for (int retry = 0; retry < 7; ++retry) {
        const int rc = auxTransferOnce(true, true, addr, buf, size, false, false);
        if (rc >= 0) return rc;
        if (rc != -11 && rc != -60) return rc;
        IODelay(1000);
    }
    return -11;
}

static int auxDpcdWrite(uint32_t addr, const uint8_t *buf, uint32_t size) {
    uint8_t tmp[16];
    if (size > sizeof(tmp)) return -22;
    memcpy(tmp, buf, size);
    for (int retry = 0; retry < 7; ++retry) {
        const int rc = auxTransferOnce(true, false, addr, tmp, size, false, false);
        if (rc >= 0) return rc;
        if (rc != -11 && rc != -60) return rc;
        IODelay(1000);
    }
    return -11;
}

static bool readEdidBlock(uint8_t blockIndex, uint8_t out[128]) {
    if (blockIndex >= 2u) {
        uint8_t seg = blockIndex >> 1;
        (void)auxTransferOnce(false, false, 0x30u, &seg, 1u, false, true);
    }
    uint8_t offset = (uint8_t)((blockIndex & 1u) * 128u);
    int rc = -1;
    for (int retry = 0; retry < 7; ++retry) {
        rc = auxTransferOnce(false, false, 0x50u, &offset, 1u, false, true);
        if (rc >= 0) break;
        IODelay(1000);
    }
    if (rc < 0) return false;
    for (uint32_t pos = 0; pos < 128u; pos += 16u) {
        const bool last = (pos + 16u >= 128u);
        rc = -1;
        for (int retry = 0; retry < 7; ++retry) {
            rc = auxTransferOnce(false, true, 0x50u, out + pos, 16u, pos > 0u, !last);
            if (rc >= 0) break;
            IODelay(1000);
        }
        if (rc < 0) return false;
    }
    if (blockIndex == 0u) {
        static constexpr uint8_t kHdr[8] = {0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00};
        if (memcmp(out, kHdr, 8) != 0) return false;
    }
    uint8_t sum = 0;
    for (int i = 0; i < 128; ++i) sum = (uint8_t)(sum + out[i]);
    return sum == 0u;
}

static bool parseDtd(const uint8_t d[18], Tb710fuDpTiming &m, bool preferred) {
    memset(&m, 0, sizeof(m));
    const uint32_t pclk10k = (uint32_t)d[0] | ((uint32_t)d[1] << 8);
    if (pclk10k == 0u) return false;
    if (d[17] & 0x80u) return false; /* skip interlaced */
    const uint32_t hAct = (uint32_t)d[2] | (((uint32_t)d[4] & 0xf0u) << 4);
    const uint32_t hBlk = (uint32_t)d[3] | (((uint32_t)d[4] & 0x0fu) << 8);
    const uint32_t vAct = (uint32_t)d[5] | (((uint32_t)d[7] & 0xf0u) << 4);
    const uint32_t vBlk = (uint32_t)d[6] | (((uint32_t)d[7] & 0x0fu) << 8);
    const uint32_t hFp  = (uint32_t)d[8] | (((uint32_t)d[11] & 0xc0u) << 2);
    const uint32_t hSw  = (uint32_t)d[9] | (((uint32_t)d[11] & 0x30u) << 4);
    const uint32_t vFp  = ((uint32_t)d[10] >> 4) | (((uint32_t)d[11] & 0x0cu) << 2);
    const uint32_t vSw  = ((uint32_t)d[10] & 0x0fu) | (((uint32_t)d[11] & 0x03u) << 4);
    if (hAct < 640u || vAct < 480u || hAct > 3840u || vAct > 2160u) return false;
    if ((hAct & 1u) != 0u) return false; /* widebus 2 px/clk requires even hActive */
    const uint64_t totalPx = (uint64_t)(hAct + hBlk) * (uint64_t)(vAct + vBlk);
    if (!totalPx) return false;
    const uint32_t pclkKhz = pclk10k * 10u;
    const uint32_t hz = (uint32_t)(((uint64_t)pclkKhz * 1000ULL + totalPx / 2ULL) / totalPx);
    if (hz < 24u || hz > 144u) return false;

    m.pixel_clock_khz = pclkKhz;
    m.h_active        = (uint16_t)hAct;
    m.h_blank         = (uint16_t)hBlk;
    m.h_front_porch   = (uint16_t)hFp;
    m.h_sync_width    = (uint16_t)hSw;
    m.v_active        = (uint16_t)vAct;
    m.v_blank         = (uint16_t)vBlk;
    m.v_front_porch   = (uint16_t)vFp;
    m.v_sync_width    = (uint16_t)vSw;
    m.refresh_hz      = (uint16_t)hz;
    m.h_sync_neg      = (uint8_t)((d[17] & 0x02u) == 0u ? 1u : 0u);
    m.v_sync_neg      = (uint8_t)((d[17] & 0x04u) == 0u ? 1u : 0u);
    m.preferred       = preferred ? 1u : 0u;
    return true;
}

static bool modeFitsBudget(const Tb710fuDpTiming &m, uint32_t lanes, uint32_t rateMbps) {
    if (!m.h_active || !m.v_active || !m.pixel_clock_khz || !lanes || !rateMbps) return false;
    if (m.h_active < 640u || m.v_active < 480u || m.h_active > 3840u || m.v_active > 2160u ||
        ((m.h_active | m.h_blank | m.h_front_porch | m.h_sync_width) & 1u) ||
        !m.h_sync_width || !m.v_sync_width ||
        m.h_blank <= m.h_front_porch + m.h_sync_width ||
        m.v_blank <= m.v_front_porch + m.v_sync_width ||
        m.refresh_hz < 24u || m.refresh_hz > 144u) return false;
    const uint64_t stride = ((uint64_t)m.h_active * 4ull + 63ull) & ~63ull;
    if (stride * (uint64_t)m.v_active > kMaxFrameBytes) return false;
    if (gDp.sinkMaxTmdsKhz != 0u && m.pixel_clock_khz > gDp.sinkMaxTmdsKhz) return false;
    /* Effective 8b/10b link bandwidth in kbps = lanes * rateMbps * 800; keep 95% margin */
    const uint64_t reqKbps = (uint64_t)m.pixel_clock_khz * 24ull;
    const uint64_t maxKbps = (uint64_t)lanes * (uint64_t)rateMbps * 800ull * 95ull / 100ull;
    return reqKbps <= maxKbps;
}

static uint32_t maxPclkForLinkKhz(uint32_t lanes, uint32_t rateMbps) {
    if (!lanes || !rateMbps) return 0u;
    uint32_t maxP = (uint32_t)(((uint64_t)lanes * (uint64_t)rateMbps * 800ull * 95ull) / (100ull * 24ull));
    if (gDp.sinkMaxTmdsKhz != 0u && gDp.sinkMaxTmdsKhz < maxP) maxP = gDp.sinkMaxTmdsKhz;
    return maxP;
}

static Tb710fuDpTiming makeCeaMode(uint32_t vic) {
    Tb710fuDpTiming m = {};
    switch (vic) {
    // Progressive RGB timings from CTA-861 (see linux/v4l2-dv-timings.h).
    // A VIC is only published when present in a regular Video Data Block.
    case 1u:  m = { 25175u,  640, 160,   16, 96,  480, 45, 10, 2, 60, 1, 1, 0, 0}; break;
    case 2u: case 3u:
              m = { 27000u,  720, 138,   16, 62,  480, 45,  9, 6, 60, 1, 1, 0, 0}; break;
    case 17u: case 18u:
              m = { 27000u,  720, 144,   12, 64,  576, 49,  5, 5, 50, 1, 1, 0, 0}; break;
    case 19u: m = { 74250u, 1280, 700,  440, 40,  720, 30,  5, 5, 50, 0, 0, 0, 0}; break;
    case 31u: m = {148500u, 1920, 720,  528, 44, 1080, 45,  4, 5, 50, 0, 0, 0, 0}; break;
    case 32u: m = { 74250u, 1920, 830,  638, 44, 1080, 45,  4, 5, 24, 0, 0, 0, 0}; break;
    case 33u: m = { 74250u, 1920, 720,  528, 44, 1080, 45,  4, 5, 25, 0, 0, 0, 0}; break;
    case 34u: m = { 74250u, 1920, 280,   88, 44, 1080, 45,  4, 5, 30, 0, 0, 0, 0}; break;
    case 41u: m = {148500u, 1280, 700,  440, 40,  720, 30,  5, 5,100, 0, 0, 0, 0}; break;
    case 47u: m = {148500u, 1280, 370,  110, 40,  720, 30,  5, 5,120, 0, 0, 0, 0}; break;
    case 64u: m = {297000u, 1920, 720,  528, 44, 1080, 45,  4, 5,100, 0, 0, 0, 0}; break;
    case 93u: m = {297000u, 3840,1660, 1276, 88, 2160, 90,  8,10, 24, 0, 0, 0, 0}; break;
    case 94u: m = {297000u, 3840,1440, 1056, 88, 2160, 90,  8,10, 25, 0, 0, 0, 0}; break;
    case 96u: m = {594000u, 3840,1440, 1056, 88, 2160, 90,  8,10, 50, 0, 0, 0, 0}; break;
    case 97u: /* 3840x2160@60 */
        m = {594000u, 3840, 560, 176, 88, 2160, 90, 8, 10, 60, 0, 0, 0, 0};
        break;
    case 95u: /* 3840x2160@30 */
        m = {297000u, 3840, 560, 176, 88, 2160, 90, 8, 10, 30, 0, 0, 0, 0};
        break;
    case 63u: /* 1920x1080@120 */
        m = {297000u, 1920, 280, 88, 44, 1080, 45, 4, 5, 120, 0, 0, 0, 0};
        break;
    case 16u: /* 1920x1080@60 */
        m = {148500u, 1920, 280, 88, 44, 1080, 45, 4, 5, 60, 0, 0, 0, 0};
        break;
    case 4u: /* 1280x720@60 */
        m = {74250u, 1280, 370, 110, 40, 720, 30, 5, 5, 60, 0, 0, 0, 0};
        break;
    default:
        return m;
    }
    m.timing_key = (uint8_t)vic;
    return m;
}

static bool sameTiming(const Tb710fuDpTiming &a, const Tb710fuDpTiming &b) {
    return a.pixel_clock_khz == b.pixel_clock_khz && a.refresh_hz == b.refresh_hz &&
           a.h_active == b.h_active && a.h_blank == b.h_blank &&
           a.h_front_porch == b.h_front_porch && a.h_sync_width == b.h_sync_width &&
           a.v_active == b.v_active && a.v_blank == b.v_blank &&
           a.v_front_porch == b.v_front_porch && a.v_sync_width == b.v_sync_width &&
           a.h_sync_neg == b.h_sync_neg && a.v_sync_neg == b.v_sync_neg;
}

/* The working P276MV capture used the full pixel clock on a two-lane
 * HBR2 converter. Do not change native DP, DP-only pins, fallback link
 * rates, or CVT timings that happen to have the same resolution. */
static bool singlePixelDock(const Tb710fuDpTiming &m) {
    return gDp.isBranchConverter && gDp.muxCtrl == 3u &&
           (gDp.pinAssignment == 4u || gDp.pinAssignment == 6u) &&
           gDp.trainedLanes == 2u && gDp.trainedRateMbps == 5400u &&
           (gDp.forceMode == 0 || gDp.forceMode == 11 || gDp.forceMode == 12) &&
           (sameTiming(m, makeCeaMode(16)) || sameTiming(m, makeCeaMode(4)));
}

static bool matchesSelection(const Tb710fuDpTiming &m) {
    switch (gDp.forceMode) {
    case 0: return true;
    case 1: case 11: return sameTiming(m, makeCeaMode(16));
    case 2: case 12: return sameTiming(m, makeCeaMode(4));
    case 3: return m.h_active == 2560 && m.v_active == 1440 && m.refresh_hz == 60;
    default: return false;
    }
}

static bool isBetterPreferred(const Tb710fuDpTiming &a, const Tb710fuDpTiming &b) {
    // Keep 4K24/30 selectable, but prefer a desktop-rate mode when available.
    const bool a60 = a.refresh_hz >= 59u, b60 = b.refresh_hz >= 59u;
    if (a60 != b60) return a60;
    const uint32_t aArea = (uint32_t)a.h_active * a.v_active;
    const uint32_t bArea = (uint32_t)b.h_active * b.v_active;
    if (aArea != bArea) return aArea > bArea;
    if (a.preferred != b.preferred) return a.preferred != 0;
    // At equal size, the validated CTA60 path is a better dock default than
    // a high-refresh or reduced-blanking variant. Do not hide those variants.
    if (gDp.isBranchConverter) {
        const auto cta = makeCeaMode(16);
        const bool ca = sameTiming(a, cta), cb = sameTiming(b, cta);
        if (ca != cb) return ca;
    }
    return a.refresh_hz > b.refresh_hz;
}

static void addModeUnique(Tb710fuDpTiming m, uint32_t lanes, uint32_t rateMbps) {
    // Native panel geometry is independent of the current cable budget.
    if (m.preferred && !gDp.nativeMode.h_active) gDp.nativeMode = m;
    if (!matchesSelection(m) || !modeFitsBudget(m, lanes, rateMbps)) return;
    auto *list = gDp.modes;
    unsigned &count = gDp.modeCount;
    unsigned worst = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (sameTiming(list[i], m)) {
            if (m.preferred) list[i].preferred = 1u;
            return;
        }
        if (isBetterPreferred(list[worst], list[i])) worst = i;
    }
    if (count < TB710FU_DP_MAX_MODES) list[count++] = m;
    else if (isBetterPreferred(m, list[worst])) list[worst] = m;
}

static void parseEdidIdentity(const uint8_t e[128]) {
    const uint16_t rawMfg = (uint16_t)(((uint16_t)e[8] << 8) | e[9]);
    gDp.mfg[0] = (char)('A' - 1 + ((rawMfg >> 10) & 0x1fu));
    gDp.mfg[1] = (char)('A' - 1 + ((rawMfg >> 5) & 0x1fu));
    gDp.mfg[2] = (char)('A' - 1 + (rawMfg & 0x1fu));
    gDp.mfg[3] = '\0';
    for (int i = 0; i < 3; ++i) {
        if (gDp.mfg[i] < 'A' || gDp.mfg[i] > 'Z') {
            strlcpy(gDp.mfg, "DPX", sizeof(gDp.mfg));
            break;
        }
    }
    gDp.productId = (uint16_t)((uint16_t)e[10] | ((uint16_t)e[11] << 8));
    gDp.widthCm = e[21];
    gDp.heightCm = e[22];
    strlcpy(gDp.monitorName, "External DP", sizeof(gDp.monitorName));
    for (int off = 54; off <= 108; off += 18) {
        if (e[off] == 0 && e[off + 1] == 0 && e[off + 2] == 0 && e[off + 3] == 0xfc) {
            int j = 0;
            for (int k = 0; k < 13 && j < 15; ++k) {
                char c = (char)e[off + 5 + k];
                if (c == '\n' || c == '\r' || c == '\0') break;
                if (c >= 32 && c < 127) gDp.monitorName[j++] = c;
            }
            while (j > 0 && gDp.monitorName[j - 1] == ' ') --j;
            if (j > 0) gDp.monitorName[j] = '\0';
        }
    }
}

// The sink's HDMI VSDB and the DP branch are independent limits. HDMI
// Forum VSDB overrides the legacy VSDB; neither can raise the branch cap.
static uint32_t edidTmdsKhz() {
    uint32_t legacy = 0, forum = 0;
    for (unsigned off = 128u; off + 128u <= gDp.edidLen; off += 128u) {
        const auto *e = gDp.edidRaw + off;
        if (e[0] != 2 || e[1] < 3 || e[2] > 127) continue;
        for (unsigned p = 4; p < e[2];) {
            const uint8_t header = e[p++];
            const unsigned len = header & 31u;
            if (p + len > e[2]) break;
            const auto *v = e + p;
            if ((header >> 5) == 3u) {
                if (len >= 7 && v[0] == 3 && v[1] == 12 && v[2] == 0) legacy = v[6];
                if (len >= 5 && v[0] == 0xd8 && v[1] == 0x5d && v[2] == 0xc4) forum = v[4];
            }
            p += len;
        }
    }
    return (forum ? forum : legacy) * 5000u;
}

static void collectModesForLink(uint32_t lanes, uint32_t rateMbps) {
    gDp.modeCount = 0u;
    gDp.activeModeValid = false;
    gDp.activeMode = {};
    gDp.nativeMode = {};
    if (gDp.edidLen >= 128u) {
        for (unsigned off = 54; off <= 108; off += 18) {
            Tb710fuDpTiming m = {};
            const bool preferred = off == 54 && (gDp.edidRaw[24] & 2u);
            if (parseDtd(gDp.edidRaw + off, m, preferred)) {
                m.timing_key = (uint8_t)(128u + (off - 54) / 18);
                addModeUnique(m, lanes, rateMbps);
            }
        }
        for (unsigned blk = 1u; blk < gDp.edidLen / 128u; ++blk) {
            const auto *eb = gDp.edidRaw + blk * 128u;
            if (eb[0] != 2 || eb[1] < 3 || eb[2] < 4 || eb[2] > 127) continue;
            const unsigned dtdOff = eb[2];
            for (unsigned p = 4; p < dtdOff;) {
                const uint8_t header = eb[p++];
                const unsigned len = header & 31u;
                if (p + len > dtdOff) break;
                // Only normal SVDs carry RGB. 193..253 are extended VICs,
                // not native-bit aliases. Never promote a YCbCr420-only VIC.
                if ((header >> 5) == 2u) {
                    for (unsigned i = 0; i < len; ++i) {
                        const uint8_t svd = eb[p+i];
                        if (svd >= 193u) continue;
                        auto m = makeCeaMode(svd & 0x7fu);
                        if (!m.h_active) continue;
                        m.preferred = (svd & 0x80u) != 0;
                        addModeUnique(m, lanes, rateMbps);
                    }
                }
                p += len;
            }
            unsigned idx = 0;
            for (unsigned off = dtdOff; off + 18u <= 127u; off += 18u, ++idx) {
                Tb710fuDpTiming m = {};
                if (parseDtd(eb + off, m, idx < (eb[3] & 15u))) {
                    m.timing_key = (uint8_t)(128u + 16u * blk + idx);
                    addModeUnique(m, lanes, rateMbps);
                }
            }
        }
    }
    // Only a missing EDID or an explicit diagnostic permits synthetic CTA.
    // A valid EDID with no supported RGB timings is not a missing EDID.
    if (!gDp.modeCount && (gDp.edidLen < 128u || gDp.forceMode)) {
        addModeUnique(makeCeaMode(16u), lanes, rateMbps);
        addModeUnique(makeCeaMode(4u), lanes, rateMbps);
    }
    if (!gDp.modeCount) return;
    unsigned best = 0;
    for (unsigned i = 1; i < gDp.modeCount; ++i) {
        if (isBetterPreferred(gDp.modes[i], gDp.modes[best])) best = i;
    }
    if (gDp.forceMode) {
        gDp.modes[0] = gDp.modes[best];
        best = 0;
        gDp.modeCount = 1;
    }
    for (unsigned i = 0; i < gDp.modeCount; ++i) gDp.modes[i].preferred = (i == best);
    gDp.activeMode = gDp.modes[best];
    if (!gDp.nativeMode.h_active) gDp.nativeMode = gDp.activeMode;
    gDp.activeModeValid = true;
}

static bool crDone(const uint8_t st[6], uint32_t lanes) {
    for (uint32_t i = 0; i < lanes; ++i) {
        const uint8_t b = (st[i / 2u] >> ((i & 1u) * 4u)) & 0x0fu;
        if ((b & 0x01u) == 0u) return false;
    }
    return true;
}

static bool eqDone(const uint8_t st[6], uint32_t lanes) {
    if ((st[2] & 0x01u) == 0u) return false;
    for (uint32_t i = 0; i < lanes; ++i) {
        const uint8_t b = (st[i / 2u] >> ((i & 1u) * 4u)) & 0x0fu;
        if ((b & 0x07u) != 0x07u) return false;
    }
    return true;
}

static void extractAdjust(const uint8_t st[6], uint32_t lanes, uint8_t &vOut, uint8_t &pOut) {
    uint8_t v = 0u, p = 0u;
    for (uint32_t i = 0; i < lanes; ++i) {
        const uint8_t adj = (st[4u + (i / 2u)] >> ((i & 1u) * 4u)) & 0x0fu;
        const uint8_t lv = adj & 0x03u;
        const uint8_t lp = (adj >> 2) & 0x03u;
        if (lv > v) v = lv;
        if (lp > p) p = lp;
    }
    if (v + p > 3u) p = (uint8_t)(3u - v);
    vOut = v;
    pOut = p;
}

static bool setPatternStateBit(uint32_t stateBit) {
    const uint32_t patBit = 1u << (stateBit - 1u);
    const uint32_t readyBit = patBit << 3;
    wr(kLink + kRegStateCtrl, 0u);
    wr(kLink + kRegStateCtrl, patBit);
    for (unsigned i = 0; i < 400u; ++i) {
        const uint32_t ml = rd(kLink + kRegMainlinkReady);
        gDp.lastMlReady = ml;
        if (ml == UINT32_MAX) return false;
        if (ml & readyBit) return true;
        IODelay(50);
    }
    return false;
}

static int writeLaneLevels(uint32_t linkRateMbps, uint32_t lanes, uint8_t v, uint8_t p) {
    DpPhy::setSwingPre(linkRateMbps, v, p);
    uint8_t laneBuf[4];
    const uint8_t laneByte = (uint8_t)(v | (v >= 3u ? 0x04u : 0u) |
                                       ((uint32_t)p << 3) | (p >= 3u ? 0x20u : 0u));
    for (uint32_t i = 0; i < lanes; ++i) laneBuf[i] = laneByte;
    return auxDpcdWrite(0x00103u, laneBuf, lanes);
}

// Only after DPU drain. A video indication (e.g. 0x8001) can outlive the
// stream; leave neither PUSH_IDLE nor CRC generation latched across clock gating.
static void stopSourceLocked() {
    if (!gDp.mapped) return;
    const auto &phy = DpPhy::gPhy;
    if (phy.pixelClkOn) {
        wr(kP0 + kRegTpgMainCtrl, 0u);
        wr(kP0 + kRegTimingEngineEn, 0u);
        wr(kP0 + kRegBistEnable, 0u);
    }
    if (!phy.linkClkOn) return;
    const uint32_t ctrl = rd(kLink + kRegMainlinkCtrl);
    if ((ctrl & 1u) && phy.pixelClkOn) {
        wr(kLink + kRegStateCtrl, 1u << 8); // PUSH_IDLE only for a running stream
        IODelay(2000);
    }
    wr(kLink + kRegMainlinkCtrl, ctrl & ~1u);
    wr(kLink + kRegStateCtrl, 0u);
    wr(kLink + kRegSrcCrcCtrl, 0u);
    wr(kLink + kRegMisrCtrl, 0u);
}

static void powerDownSourceLocked(bool keepAux) {
    stopSourceLocked();
    DpPhy::powerOff(keepAux);
    if (keepAux) IODelay(1000);
}

static void resetController() {
    const uint32_t reset = rd(kAhb + kRegSwReset);
    wr(kAhb + kRegSwReset, reset | 1u);
    IODelay(1000);
    wr(kAhb + kRegSwReset, reset & ~1u);
}

static void configureSource(uint32_t lanes, bool enhanced) {
    wr(kLink + kRegLaneMapping, 0xe4u);
    wr(kLink + kRegHbr2ScramReset, 0x2000u);
    wr(kLink + kRegCompModeCtrl, 0u);
    uint32_t cfg = (2u << 13) | ((lanes - 1u) << 4) | (1u << 8) | 0x07u;
    if (enhanced) cfg |= 0x40u;
    wr(kLink + kRegConfigCtrl, cfg);
    wr(kLink + kRegMisc1Misc0, (1u << 5) | 1u); // synchronous RGB, 8 bpc
    const uint32_t safeLevel = lanes >= 4u ? 5u : (lanes == 2u ? 8u : 14u);
    wr(kLink + kRegMainlinkLevels, (rd(kLink + kRegMainlinkLevels) & 0xfe0u) | safeLevel);
}

static void enableTrainingSource(uint32_t lanes, bool enhanced) {
    wr(kLink + kRegStateCtrl, 0u);
    configureSource(lanes, enhanced);
    uint32_t ctrl = rd(kLink + kRegMainlinkCtrl);
    ctrl &= ~(3u | (1u << 8) | (3u << 23));
    ctrl |= 1u << 25; // FB_BOUNDARY_SEL, non-MST
    wr(kLink + kRegMainlinkCtrl, ctrl);
    wr(kLink + kRegMainlinkCtrl, ctrl | 2u);
    wr(kLink + kRegMainlinkCtrl, ctrl);
    wr(kLink + kRegMainlinkCtrl, ctrl | 1u);
}

static void clearStreamEvidence() {
    gDp.lastIntr2 = gDp.lastMlReady = 0u;
    gDp.sinkSync205 = 0xffu;
    gDp.sinkSyncValid = gDp.firstFrame = false;
    gDp.bistActive = false;
}

static bool sinkSupportsTps4() {
    return gDp.dpcd[0] >= 0x14u && (gDp.dpcd[3] & 0x80u);
}

static bool trainLink(uint32_t linkRateMbps, uint32_t lanes, bool reverse, bool enhanced, bool tps3) {
    ++gDp.trainingAttempts;
    gDp.lastLinkRateTry = linkRateMbps;
    memset(gDp.lastTrainSt, 0, sizeof(gDp.lastTrainSt));
    clearStreamEvidence();
    gDp.lastErr = 0;
    const uint8_t d0 = 0x01u;
    (void)auxDpcdWrite(0x00600u, &d0, 1u);
    IODelay(2000);

    // No LINK MMIO until both DISP_CC branches are confirmed running.
    if (!DpPhy::configureLink(linkRateMbps, lanes, reverse)) {
        gDp.lastErr = -101;
        return false;
    }
    // SM8650: the early AUX reset runs with link_clk gated and cannot substitute
    // for this pulse after MAINLINK_ENABLE (Caihong dpTrainAt / Sheng dpTrainAt).
    enableTrainingSource(lanes, enhanced);
    resetController();
    ++gDp.clockedResets;
    if (!(rd(kLink + kRegMainlinkCtrl) & 1u)) enableTrainingSource(lanes, enhanced);
    if (!(rd(kAux + kRegAuxCtrl) & 1u)) auxResetAndEnable();
    if (!(rd(kLink + kRegMainlinkCtrl) & 1u) || !(rd(kAux + kRegAuxCtrl) & 1u)) {
        gDp.lastErr = -112;
        return false;
    }

    uint8_t linkCfg[2];
    linkCfg[0] = (uint8_t)(linkRateMbps / 270u);
    linkCfg[1] = (uint8_t)(lanes | (enhanced ? 0x80u : 0x00u));
    if (auxDpcdWrite(0x00100u, linkCfg, 2u) < 0) {
        gDp.lastErr = -102;
        return false;
    }
    const uint8_t encoding[2] = {0x00u, 0x01u};
    (void)auxDpcdWrite(0x00107u, encoding, 2u);

    /* Stage 1: Clock Recovery (TPS1) */
    if (!setPatternStateBit(1u)) {
        ++gDp.tps1Timeouts;
        gDp.lastErr = -110;
        printf("TB710FU DP: TPS1 timeout %ux%u ctrl=%x state=%x ml=%x\n", lanes, linkRateMbps,
               rd(kLink + kRegMainlinkCtrl), rd(kLink + kRegStateCtrl), gDp.lastMlReady);
        return false;
    }
    const uint8_t pat1 = 0x21u;
    if (auxDpcdWrite(0x00102u, &pat1, 1u) < 0) {
        gDp.lastErr = -103;
        return false;
    }
    uint8_t v = 0u, p = 0u;
    if (writeLaneLevels(linkRateMbps, lanes, v, p) < 0) {
        gDp.lastErr = -103;
        return false;
    }

    uint8_t st[6] = {};
    bool okCr = false;
    for (int iter = 0; iter < 5; ++iter) {
        IODelay(1000);
        if (auxDpcdRead(0x00202u, st, 6u) < 0) {
            gDp.lastErr = -104;
            return false;
        }
        memcpy(gDp.lastTrainSt, st, 6u);
        if (crDone(st, lanes)) { okCr = true; break; }
        extractAdjust(st, lanes, v, p);
        if (writeLaneLevels(linkRateMbps, lanes, v, p) < 0) {
            gDp.lastErr = -103;
            return false;
        }
    }
    if (!okCr) {
        const uint8_t patOff = 0x00u;
        (void)auxDpcdWrite(0x00102u, &patOff, 1u);
        wr(kLink + kRegStateCtrl, 0u);
        gDp.lastErr = -105;
        return false;
    }

    // msm_dp_ctrl_link_train_2: TPS4 is state bit 3 at the source but
    // pattern 7 at the sink. Unlike TPS2/3 it requires scrambling enabled.
    const bool tps4 = sinkSupportsTps4();
    const uint32_t eqStateBit = tps4 ? 4u : (tps3 ? 3u : 2u);
    const uint8_t eqPatDpcd = tps4 ? 0x07u : (tps3 ? 0x23u : 0x22u);
    if (!setPatternStateBit(eqStateBit)) {
        gDp.lastErr = -111;
        return false;
    }
    if (auxDpcdWrite(0x00102u, &eqPatDpcd, 1u) < 0) {
        gDp.lastErr = -106;
        return false;
    }
    bool okEq = false;
    for (int iter = 0; iter <= 5; ++iter) {
        IODelay(4000);
        if (auxDpcdRead(0x00202u, st, 6u) < 0) {
            gDp.lastErr = -107;
            return false;
        }
        memcpy(gDp.lastTrainSt, st, 6u);
        if (!crDone(st, lanes)) { gDp.lastErr = -108; break; }
        if (eqDone(st, lanes)) { okEq = true; break; }
        extractAdjust(st, lanes, v, p);
        if (writeLaneLevels(linkRateMbps, lanes, v, p) < 0) {
            gDp.lastErr = -106;
            return false;
        }
    }
    if (!okEq) {
        const uint8_t patOff = 0x00u;
        (void)auxDpcdWrite(0x00102u, &patOff, 1u);
        wr(kLink + kRegStateCtrl, 0u);
        if (gDp.lastErr != -108) gDp.lastErr = -109;
        return false;
    }

    const uint8_t patOff = 0x00u;
    // EQ alone is insufficient: the sink may still be showing a training
    // pattern. Never publish a successful link before it acknowledges exit.
    if (auxDpcdWrite(0x00102u, &patOff, 1u) != 1) {
        wr(kLink + kRegStateCtrl, 0u);
        gDp.lastErr = -113;
        return false;
    }
    IODelay(4000);
    wr(kLink + kRegStateCtrl, 0x00u);
    gDp.lastMlReady = rd(kLink + kRegMainlinkReady);

    gDp.trainedRateMbps = linkRateMbps;
    gDp.trainedLanes = lanes;
    gDp.swingLvl = v;
    gDp.preLvl = p;
    gDp.enhancedFraming = enhanced;
    gDp.tps3Capable = tps3;
    return true;
}

static void beginStreamAttemptLocked() {
    ++gDp.streamAttempt;
    gDp.stage = 4;
    gDp.lastErr = 0;
    clearStreamEvidence();
}

static bool failStreamLocked(int error) {
    gDp.stage = -5;
    gDp.lastErr = error;
    gDp.bistActive = false;
    if (!DpScanout::stop()) {
        gDp.stage = -6; // retain mappings and clocks until a confirmed drain
    } else if (gDp.mapped) {
        if (DpPhy::gPhy.linkClkOn) wr(kLink + kRegStateCtrl, 0u);
        if (DpPhy::gPhy.pixelClkOn) {
            wr(kP0 + kRegTimingEngineEn, 0u);
            wr(kP0 + kRegBistEnable, 0u);
            wr(kP0 + kRegTpgMainCtrl, 0u);
        }
    }
    printf("TB710FU DP: stream refused err=%d frame=%d i2=%x ml=%x drain=%d\n",
           error, gDp.firstFrame, gDp.lastIntr2, gDp.lastMlReady, gDp.stage == -6);
    return false;
}

static bool sendVideoLocked(const Tb710fuDpTiming &m, bool tpg) {
    // Two frame periods plus guard time, including 24/30 Hz. TPG has no DPU frame counter.
    const uint32_t budgetUs = 2000000u / m.refresh_hz + 5000u;
    if (!tpg) {
        const uint32_t initial = DpScanout::frameCount();
        for (unsigned elapsed = 0; elapsed < budgetUs; elapsed += 500u) {
            IODelay(500);
            if (DpScanout::frameCount() != initial && DpScanout::routeSettled()) {
                gDp.firstFrame = true;
                break;
            }
        }
        if (!gDp.firstFrame) return failStreamLocked(-121);
    }
    // INTR_STATUS2 has status/ack/mask triplets. Poll without unmasking a CPU IRQ.
    // Ack an old completion *after* deasserting SEND_VIDEO, then prove it cleared.
    wr(kLink + kRegStateCtrl, 0u);
    IODelay(200);
    if (rd(kAhb + kRegIntrStatus2) & 1u) wr(kAhb + kRegIntrStatus2, 2u);
    gDp.lastIntr2 = rd(kAhb + kRegIntrStatus2);
    if (gDp.lastIntr2 & 1u) return failStreamLocked(-122);
    wr(kLink + kRegStateCtrl, 0x80u);
    for (unsigned elapsed = 0; elapsed < budgetUs + 40000u; elapsed += 100u) {
        gDp.lastIntr2 = rd(kAhb + kRegIntrStatus2);
        gDp.lastMlReady = rd(kLink + kRegMainlinkReady);
        if ((gDp.lastIntr2 & gDp.lastMlReady & 1u) != 0u) break;
        IODelay(100);
    }
    if (!(gDp.lastIntr2 & 1u)) return failStreamLocked(-123);
    if (!(gDp.lastMlReady & 1u)) return failStreamLocked(-124);
    // 0x205 is downstream telemetry, not proof of a visible image. Don't hold the
    // IOMFB gate through seven retries or substitute a previous receiver's answer.
    IODelay(4000);
    uint8_t sink = 0u;
    if (auxTransferOnce(true, true, 0x205u, &sink, 1u, false, false) == 1) {
        gDp.sinkSync205 = sink;
        gDp.sinkSyncValid = true;
    }
    gDp.lastMlReady = rd(kLink + kRegMainlinkReady);
    if (!(gDp.lastMlReady & 1u)) return failStreamLocked(-124);
    gDp.activeMode = m;
    gDp.activeModeValid = true;
    gDp.dpuRestarting = false;
    gDp.bistActive = tpg;
    gDp.stage = 5;
    gDp.lastErr = 0;
    return true;
}

static bool linkStillLockedLocked() {
    if (!gDp.mapped || gDp.trainedLanes == 0u) return false;
    uint8_t st[6] = {};
    if (auxDpcdRead(0x00202u, st, 6u) < 0) return false;
    memcpy(gDp.lastTrainSt, st, 6u);
    return crDone(st, gDp.trainedLanes) && eqDone(st, gDp.trainedLanes);
}

/* Program SM8650 DP pixel clock, MSA, TU, and P0 registers.
 * When sendVideo is false, caller brings up DPU INTF_0 first and then pulses 0 -> 0x80. */
static bool programStreamLocked(const Tb710fuDpTiming &m, bool enableTpg, bool sendVideo) {
    if (DpScanout::isActive() || !gDp.mapped || !DpPhy::gPhy.linkClkOn) return false;
    beginStreamAttemptLocked();
    if (!matchesSelection(m) || !modeFitsBudget(m, gDp.trainedLanes, gDp.trainedRateMbps))
        return failStreamLocked(-126);
    const bool single = singlePixelDock(m);
    uint32_t pixM = 0u, pixN = 0u;
    if (!DpPhy::configurePixelClock(m.pixel_clock_khz, gDp.trainedRateMbps, &pixM, &pixN, single))
        return failStreamLocked(-120);
    wr(kP0 + kRegDscDto, 0u);

    /* Re-apply source format after the pixel clock has been enabled. */
    configureSource(gDp.trainedLanes, gDp.enhancedFraming);

    /* Select SDE peripheral flush before the single-pixel MSA update. */
    uint32_t ml = rd(kLink + kRegMainlinkCtrl) & ~(3u << 23);
    ml |= 1u | (1u << 25);
    if (single) wr(kLink + kRegMainlinkCtrl, ml | (3u << 23));

    const uint32_t lclkKhz = gDp.trainedRateMbps * 100u;
    uint32_t nvid = 0x8000u;
    uint32_t mvid = (uint32_t)(((uint64_t)m.pixel_clock_khz * nvid + lclkKhz / 2u) / lclkKhz);
    if (single) {
        /* HBR2 VCO_DIV / link = 1350/540 = 5/2. Scale both terms together
         * as in the known-good dock stream, without rounding the pixel ratio. */
        if (!pixN || pixN > 0x8000u) return failStreamLocked(-120);
        const uint32_t scale = 0x8000u / pixN;
        mvid = pixM * 5u * scale;
        nvid = pixN * 2u * scale;
    }
    wr(kLink + kRegSwMvid, mvid);
    wr(kLink + kRegSwNvid, nvid);

    const uint32_t hTotal = (uint32_t)m.h_active + (uint32_t)m.h_blank;
    const uint32_t vTotal = (uint32_t)m.v_active + (uint32_t)m.v_blank;
    const uint32_t hBack = (m.h_blank > m.h_front_porch + m.h_sync_width)
        ? ((uint32_t)m.h_blank - m.h_front_porch - m.h_sync_width) : 16u;
    const uint32_t vBack = (m.v_blank > m.v_front_porch + m.v_sync_width)
        ? ((uint32_t)m.v_blank - m.v_front_porch - m.v_sync_width) : 4u;
    const uint32_t hStart = (uint32_t)m.h_sync_width + hBack;
    const uint32_t vStart = (uint32_t)m.v_sync_width + vBack;

    wr(kLink + kRegTotalHorVer, (vTotal << 16) | hTotal);
    wr(kLink + kRegStartHorVer, (vStart << 16) | hStart);
    wr(kLink + kRegSyncWidthPol,
       ((uint32_t)(m.v_sync_neg & 1u) << 31) | ((uint32_t)m.v_sync_width << 16) |
       ((uint32_t)(m.h_sync_neg & 1u) << 15) | (uint32_t)m.h_sync_width);
    wr(kLink + kRegActiveHorVer, ((uint32_t)m.v_active << 16) | (uint32_t)m.h_active);

    /* Transfer Unit (TU=64 -> DP_TU=63) with exact VALID_BOUNDARY_2 moderation */
    const uint32_t tuSize = 64u;
    const uint64_t pclkBytes = (uint64_t)m.pixel_clock_khz * 3ull;
    const uint64_t linkBytes = (uint64_t)lclkKhz * (uint64_t)gDp.trainedLanes;
    uint32_t validUpper = 32u;
    uint32_t vb2 = 0u;
    if (linkBytes) {
        const uint64_t num = (uint64_t)tuSize * pclkBytes;
        const uint32_t fl = (uint32_t)(num / linkBytes);
        const uint64_t rem = num % linkBytes;
        if (rem == 0ull) {
            validUpper = fl ? fl : 1u;
        } else {
            validUpper = (fl + 1u <= tuSize) ? (fl + 1u) : tuSize;
            const uint32_t validLower = fl ? fl : 1u;
            uint32_t bestU = 1u, bestL = 1u;
            uint64_t bestErr = ~0ull;
            for (uint32_t u = 1u; u <= 15u; ++u) {
                for (uint32_t l = 1u; l <= 15u; ++l) {
                    const uint64_t lhs = (uint64_t)u * linkBytes;
                    const uint64_t rhs = (uint64_t)(u + l) * rem;
                    const uint64_t diff = (lhs >= rhs) ? (lhs - rhs) : (rhs - lhs);
                    const uint64_t err = diff / (u + l);
                    if (err < bestErr) {
                        bestErr = err;
                        bestU = u;
                        bestL = l;
                        if (diff == 0ull) break;
                    }
                }
            }
            vb2 = 1u | (validLower << 1) | (bestU << 16) | (bestL << 20);
        }
    }
    /* On the dock the FIFO margin is eight *pixel* periods in link clocks. */
    const uint32_t margin = single
        ? (8u * lclkKhz + m.pixel_clock_khz - 1u) / m.pixel_clock_khz : 8u;
    uint32_t delayStart = (tuSize > validUpper ? (tuSize - validUpper) : 0u) + margin;
    if (delayStart < 16u) delayStart = 16u;
    const uint64_t hBlankLink = ((uint64_t)(single ? hBack : m.h_blank) * lclkKhz) / m.pixel_clock_khz;
    if (hBlankLink > 8u && delayStart > hBlankLink - 4u) {
        delayStart = (uint32_t)(hBlankLink - 4u);
    }
    if (delayStart > 1023u) delayStart = 1023u;
    wr(kLink + kRegValidBoundary, (delayStart << 16) | validUpper);
    wr(kLink + kRegTu, tuSize - 1u);
    wr(kLink + kRegValidBoundary2, vb2);

    /* Clear both timing sources while the pixel and link clocks are live. */
    wr(kP0 + kRegTimingEngineEn, 0u);
    wr(kP0 + kRegTpgMainCtrl, 0u);
    wr(kP0 + kRegBistEnable, 0u);
    wr(kLink + kRegStateCtrl, 0u);
    wr(kP0 + kRegStreamCfg, (ml >> 8) & 1u);
    const uint32_t intf = rd(kP0 + kRegIntfConfig) & ~(1u << 4);
    wr(kP0 + kRegIntfConfig, intf | (single ? 0u : (1u << 4)));
    const uint32_t engine = single ? 0u : 0x100u;
    if (enableTpg) {
        const auto t = DpScanout::intfTiming(m, single);
        wr(kP0 + kRegIntfHsyncCtl, (t.total << 16) | t.sync);
        wr(kP0 + kRegIntfVsyncPerF0, vTotal * t.total);
        wr(kP0 + kRegIntfVsyncPwF0, (uint32_t)m.v_sync_width * t.total);
        wr(kP0 + kRegIntfVsyncPerF1, 0u);
        wr(kP0 + kRegIntfVsyncPwF1, 0u);
        wr(kP0 + kRegIntfDispHctl, t.hctl);
        wr(kP0 + kRegIntfActHctl, 0u);
        wr(kP0 + kRegIntfDispVStartF0, t.vStart);
        wr(kP0 + kRegIntfDispVEndF0, t.vEnd);
        wr(kP0 + kRegIntfDispVStartF1, 0u);
        wr(kP0 + kRegIntfDispVEndF1, 0u);
        wr(kP0 + kRegIntfActVStartF0, 0u);
        wr(kP0 + kRegIntfActVEndF0, 0u);
        wr(kP0 + kRegIntfActVStartF1, 0u);
        wr(kP0 + kRegIntfActVEndF1, 0u);
        wr(kP0 + kRegIntfPolCtl, 0u);
        wr(kP0 + kRegTpgMainCtrl, 0x100u);
        wr(kP0 + kRegTpgVideoCfg, 0x05u);
        wr(kP0 + kRegBistEnable, 1u);
        wr(kP0 + kRegTimingEngineEn, engine | 1u);
    } else {
        wr(kP0 + kRegTimingEngineEn, engine);
        gDp.bistActive = false;
    }

    if (!single) {
        wr(kLink + kRegMainlinkCtrl, ml);
        DpPhy::pulseStreamMisr();
        wr(kLink + kRegMisrCtrl, 0x501u);
        wr(kLink + kRegSrcCrcCtrl, 0x101u);
    }

    return !sendVideo || sendVideoLocked(m, enableTpg);
}

/* Dispatch hotplug callback OUTSIDE gDp.lock with retain/release lifecycle protection */
struct HotplugPending {
    Tb710fuDpHotplugCb cb;
    void *ctx;
    Tb710fuDpRefFn releaseFn;
    bool plug;
    bool valid;
};

static HotplugPending takeHotplugNotificationLocked(bool plug) {
    HotplugPending p = {};
    if (!gDp.hotplugCb || gDp.hotplugNotifiedPlug == plug) return p;
    gDp.hotplugNotifiedPlug = plug;
    gDp.hotplugSeq++;
    p.cb = gDp.hotplugCb;
    p.ctx = gDp.hotplugCtx;
    p.releaseFn = gDp.hotplugRelease;
    p.plug = plug;
    p.valid = true;
    if (gDp.hotplugRetain && p.ctx) gDp.hotplugRetain(p.ctx);
    return p;
}

static inline void dpCrashMark(const char *tag) {
    if (&tb710fu_crash_mark != nullptr && tag) tb710fu_crash_mark(tag);
}

static void dispatchHotplugUnlocked(const HotplugPending &p) {
    if (!p.valid || !p.cb) return;
    dpCrashMark(p.plug ? "dp:hotplug_in" : "dp:hotplug_out");
    p.cb(p.plug, p.ctx);
    if (p.releaseFn && p.ctx) p.releaseFn(p.ctx);
}

static bool probeAuxWithPolarityLocked(bool reverse, bool dpOnly4Lane) {
    gDp.effectiveRev = reverse;
    dpCrashMark("dp:wcd");
    /* Keep USB2 D+/D- enabled in WCD939x even for 4-lane C2DP cables (monitors/hubs use USB2 Billboard/Hub) */
    if (!Wcd939x::configure(reverse, true, true)) {
        printf("TB710FU DP: WCD939x SBU switch failed rc=%d err=%x (continuing)\n",
               Wcd939x::gWcd.lastRc, Wcd939x::gWcd.lastErrStatus);
    }

    dpCrashMark("dp:phy_aux");
    resetController();
    gDp.hwVersion = rd(kAhb + kRegHwVersion);
    wr(kAhb + kRegPhyCtrl, 0x05u);
    IODelay(1000);
    wr(kAhb + kRegPhyCtrl, 0x00u);

    if (!DpPhy::initAux(reverse, dpOnly4Lane)) {
        gDp.stage = -2;
        gDp.lastErr = -19;
        return false;
    }
    auxResetAndEnable();
    gDp.stage = 1;
    if (auxDpcdRead(0x00000u, gDp.dpcd, sizeof(gDp.dpcd)) != int(sizeof(gDp.dpcd))) return false;
    gDp.dpcdNotifyCount = gDp.altNotifyCount;
    return true;
}

static bool finishDisconnectHardwareLocked() {
    dpCrashMark("dp:dpu_stop");
    if (!DpScanout::stop()) {
        /* Retain both clocks and DMA ownership. The worker retries outside the lock. */
        dpCrashMark("dp:stop_deferred");
        gDp.stage = -6;
        gDp.lastErr = -125;
        return false;
    }
    dpCrashMark("dp:phy_off");
    powerDownSourceLocked(false);
    (void)Wcd939x::configure(gDp.orientation == 1u, false, true);
    gDp.stage = gDp.faultHold ? -5 : 0;
    gDp.lastErr = gDp.faultHold;
    gDp.edidLen = 0;
    gDp.modeCount = 0;
    gDp.nativeMode = {};
    gDp.activeModeValid = false;
    gDp.bistActive = false;
    gDp.dpuRestarting = false;
    gDp.trainedRateMbps = 0;
    gDp.trainedLanes = 0;
    gDp.autoFlipped = false;
    dpCrashMark("dp:disconnected");
    printf("TB710FU DP: disconnected (hold=%d)\n", gDp.faultHold);
    return true;
}

static bool pluggedLocked() {
    return gDp.svid == 0xff01u && gDp.hpdState != 0u && gDp.muxCtrl != 0u;
}

static bool outputWantedLocked() {
    return pluggedLocked() && gDp.forceMode != 4 && !gDp.faultHold;
}

static bool isTmdsPort(uint8_t type) {
    return type == 2u || type == 3u; // DPCD 0x80: 1 VGA, 2 DVI, 3 HDMI
}

static HotplugPending runBringupLocked(bool *outFinishDisconnect) {
    if (outFinishDisconnect) *outFinishDisconnect = false;
    if (!outputWantedLocked()) {
        HotplugPending notify = {};
        if (gDp.stage != 0 || gDp.hotplugNotifiedPlug || DpScanout::isActive() ||
            DpPhy::gPhy.auxReady || DpPhy::gPhy.linkClkOn || DpPhy::gPhy.pixelClkOn) {
            /* Phase 1 of unplug: mark disconnected and notify ExternalDisplay FIRST
             * while pixel0_clk/link_clk are still ON so DPU stops and SMMU unmaps safely.
             * Phase 2 (finishDisconnectHardwareLocked) runs AFTER dispatchHotplugUnlocked(). */
            gDp.stage = 0;
            notify = takeHotplugNotificationLocked(false);
            if (outFinishDisconnect) *outFinishDisconnect = true;
        }
        return notify;
    }

    if (!gDp.mapped) {
        if (!mapMmio(gDp.dp, kDpBase, kDpBytes)) {
            gDp.stage = -1;
            gDp.lastErr = -12;
            return {};
        }
        gDp.mapped = true;
    }

    if (DpScanout::isActive() && !DpScanout::stop()) {
        gDp.stage = -6;
        gDp.lastErr = -125;
        return {};
    }
    gDp.activeModeValid = false;
    gDp.modeCount = gDp.trainedRateMbps = gDp.trainedLanes = 0;
    clearStreamEvidence();
    if (!DpPhy::enableCoreClocks()) {
        gDp.stage = -2;
        gDp.lastErr = -19;
        return {};
    }

    /* Pin assignment C(3)/E(5) or mux=2 = 4-lane DP-only (C2DP); D(4)/F(6) or mux=3 = 2-lane USB3+DP */
    const bool dpOnly4Lane = (gDp.muxCtrl == 2u) || (gDp.pinAssignment == 3u) || (gDp.pinAssignment == 5u);
    bool reverse = (gDp.orientation == 1u) ^ gDp.flipRevProbe;
    gDp.autoFlipped = false;

    bool auxOk = probeAuxWithPolarityLocked(reverse, dpOnly4Lane);
    if (!auxOk && !gDp.flipRevProbe) {
        /* Automatic polarity fallback: handles cables/adapters whose CC orientation mapping is inverted */
        reverse = !reverse;
        gDp.autoFlipped = true;
        printf("TB710FU DP: AUX failed on initial polarity, retrying rev=%d (dp4=%d)\n",
               reverse ? 1 : 0, dpOnly4Lane ? 1 : 0);
        auxOk = probeAuxWithPolarityLocked(reverse, dpOnly4Lane);
    }
    if (!auxOk) {
        gDp.stage = -3;
        gDp.lastErr = -60;
        printf("TB710FU DP: DPCD read failed (hw=0x%08x dp4=%d)\n", gDp.hwVersion, dpOnly4Lane ? 1 : 0);
        return {};
    }
    gDp.stage = 2;
    gDp.isBranchConverter = false;
    gDp.sinkMaxTmdsKhz = 0u;
    if (gDp.dpcd[5] & 0x01u) { /* DWN_STRM_PORT_PRESENT */
        const uint8_t portType = (gDp.dpcd[5] >> 1) & 0x03u; /* 2 = HDMI / DVI */
        if (portType == 2u) gDp.isBranchConverter = true;
        if (gDp.dpcd[5] & 0x10u) { /* detailed 4-byte downstream port capability @ 0x00080 */
            uint8_t dcap[4] = {};
            if (auxDpcdRead(0x00080u, dcap, 4u) >= 0) {
                gDp.isBranchConverter = isTmdsPort(dcap[0] & 0x07u);
                if (gDp.isBranchConverter) {
                    if (dcap[1] > 0u) gDp.sinkMaxTmdsKhz = (uint32_t)dcap[1] * 2500u;
                }
            }
        } else {
            uint8_t sc = 0u;
            if (auxDpcdRead(0x00080u, &sc, 1u) >= 0)
                gDp.isBranchConverter = isTmdsPort(sc & 0x07u);
        }
    }
    dpCrashMark("dp:edid");

    /* Read complete EDID (Block 0 + up to 3 extension blocks = 512 bytes) */
    gDp.edidLen = 0u;
    memset(gDp.edidRaw, 0, sizeof(gDp.edidRaw));
    if (readEdidBlock(0u, gDp.edidRaw)) {
        gDp.edidLen = 128u;
        parseEdidIdentity(gDp.edidRaw);
        const unsigned extCount = (gDp.edidRaw[126] > 3u) ? 3u : gDp.edidRaw[126];
        for (unsigned blk = 1u; blk <= extCount; ++blk) {
            if (!readEdidBlock((uint8_t)blk, gDp.edidRaw + blk * 128u)) break;
            gDp.edidLen += 128u;
        }
        gDp.stage = 3;
    } else {
        strlcpy(gDp.mfg, "DPX", sizeof(gDp.mfg));
        strlcpy(gDp.monitorName, "External DP", sizeof(gDp.monitorName));
        gDp.productId = 0;
        gDp.widthCm = 0;
        gDp.heightCm = 0;
    }

    if (gDp.isBranchConverter) {
        const uint32_t sinkLimit = edidTmdsKhz();
        if (sinkLimit && (!gDp.sinkMaxTmdsKhz || sinkLimit < gDp.sinkMaxTmdsKhz))
            gDp.sinkMaxTmdsKhz = sinkLimit;
    }
    uint32_t maxLanes = gDp.dpcd[2] & 0x1fu;
    const uint32_t hostMaxLanes = dpOnly4Lane ? 4u : 2u;
    if (maxLanes > hostMaxLanes) maxLanes = hostMaxLanes;
    if (maxLanes != 4u && maxLanes != 2u && maxLanes != 1u) maxLanes = hostMaxLanes;
    const bool enhanced = (gDp.dpcd[2] & 0x80u) != 0u;
    const bool tps3 = (gDp.dpcd[2] & 0x40u) != 0u;
    uint32_t maxRate = (uint32_t)gDp.dpcd[1] * 270u;
    if (maxRate > 8100u) maxRate = 8100u;
    if (maxRate != 8100u && maxRate != 5400u && maxRate != 2700u && maxRate != 1620u) maxRate = 2700u;

    // Descending payload, preferring more lanes at equal bandwidth. A marginal
    // pair on a C/E cable can still carry 2xHBR2 (8.64 Gbit/s) before 4xRBR
    // (5.184 Gbit/s). Reducing active lanes must not change the physical mux.
    struct TryCfg { uint32_t lanes; uint32_t rate; };
    static constexpr TryCfg tries[] = {
        {4, 5400}, {2, 8100}, {4, 2700}, {2, 5400}, {4, 1620},
        {2, 2700}, {1, 5400}, {2, 1620}, {1, 2700}, {1, 1620},
    };
    dpCrashMark("dp:train");
    bool trained = false, attempted = false;
    for (const auto &cfg : tries) {
        if (cfg.lanes > maxLanes || cfg.rate > maxRate) continue;
        // As before, only attempt HBR3 on a two-lane link, and never without TPS4.
        if (cfg.rate == 8100u && (maxLanes != 2u || !sinkSupportsTps4())) continue;
        if (attempted) powerDownSourceLocked(true);
        attempted = true;
        if (trainLink(cfg.rate, cfg.lanes, reverse, enhanced, tps3)) {
            trained = true;
            break;
        }
    }
    if (!trained) {
        gDp.stage = -4;
        printf("TB710FU DP: link training failed err=%d (dp4=%d dpcd=%02x.%02x.%02x st=%02x.%02x.%02x.%02x.%02x.%02x ml=%x)\n",
               gDp.lastErr, dpOnly4Lane ? 1 : 0, gDp.dpcd[0], gDp.dpcd[1], gDp.dpcd[2],
               gDp.lastTrainSt[0], gDp.lastTrainSt[1], gDp.lastTrainSt[2],
               gDp.lastTrainSt[3], gDp.lastTrainSt[4], gDp.lastTrainSt[5], gDp.lastMlReady);
        return {};
    }

    collectModesForLink(gDp.trainedLanes, gDp.trainedRateMbps);
    if (!gDp.activeModeValid) {
        gDp.stage = -5;
        gDp.lastErr = -126;
        return {};
    }
    gDp.stage = 4;
    gDp.lastErr = 0;
    printf("TB710FU DP: trained %ux%uMbps (dp4=%d rev=%d) '%s' modes=%u pref=%ux%u@%uHz edid=%uB\n",
           gDp.trainedLanes, gDp.trainedRateMbps, dpOnly4Lane ? 1 : 0, reverse ? 1 : 0,
           gDp.monitorName, gDp.modeCount,
           gDp.activeMode.h_active, gDp.activeMode.v_active, gDp.activeMode.refresh_hz, gDp.edidLen);

    if (gDp.bistWanted) {
        if (!programStreamLocked(gDp.activeMode, true, true))
            printf("TB710FU DP: BIST not started err=%d\n", gDp.lastErr);
        return {};
    }
    return takeHotplugNotificationLocked(true);
}

/* All OUT callbacks run synchronously on the framebuffer gate without gDp.lock.
 * In particular, never clear hotplugNotifiedPlug to fake an unplug: that drops
 * the only opportunity to drain the old head before retraining or entering TPG. */
static void processWork() {
    IOLockLock(gDp.lock);
    gDp.workPending = false;
    const bool retrain = gDp.retrainReq;
    gDp.retrainReq = false;
    const bool irqOnly = !retrain && gDp.hpdIrq && gDp.bistWanted == gDp.bistActive;
    gDp.hpdIrq = 0;
    if (irqOnly && outputWantedLocked() && gDp.stage >= 4 && linkStillLockedLocked()) {
        IOLockUnlock(gDp.lock);
        return;
    }
    bool cleanup = false;
    HotplugPending out = {};
    if (!outputWantedLocked()) {
        out = runBringupLocked(&cleanup);
    } else if (gDp.hotplugNotifiedPlug || DpScanout::isActive() || gDp.stage > 0 ||
               DpPhy::gPhy.auxReady || DpPhy::gPhy.linkClkOn || DpPhy::gPhy.pixelClkOn) {
        gDp.stage = 0;
        out = takeHotplugNotificationLocked(false);
        cleanup = true;
    }
    if (cleanup) {
        IOLockUnlock(gDp.lock);
        dispatchHotplugUnlocked(out);
        IOLockLock(gDp.lock);
        for (unsigned retry = 0; !finishDisconnectHardwareLocked(); ++retry) {
            IOLockUnlock(gDp.lock);
            if (retry >= 15u) return;
            IOSleep(50);
            IOLockLock(gDp.lock);
        }
        // An unplug/replug or new user request may have arrived during the callback.
        if (gDp.workPending) { IOLockUnlock(gDp.lock); return; }
    }
    HotplugPending pending = {};
    if (outputWantedLocked()) {
        pending = runBringupLocked(nullptr);
        if (gDp.stage < 0) {
            const int failedStage = gDp.stage, error = gDp.lastErr;
            if (finishDisconnectHardwareLocked()) {
                gDp.stage = failedStage;
                gDp.lastErr = error;
            }
        }
    }
    IOLockUnlock(gDp.lock);
    dispatchHotplugUnlocked(pending);
}

static void dpWorker(void *, wait_result_t) {
    for (;;) {
        IOLockLock(gDp.lock);
        while (!gDp.workPending) IOLockSleep(gDp.lock, &gDp.workPending, THREAD_UNINT);
        IOLockUnlock(gDp.lock);
        processWork();
    }
}

static int dpStatusSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    char buf[1536];
    uint32_t phyPd = 0u, phyOv = 0u, phyMd = 0u, phyTc = 0u, auxCbcr = 0u, linkDiv = 0u, clkAct = 0u;
    uint32_t dhw[6] = {};
    uint32_t ext[23] = {};
    tb710fu_ext_display_stats(ext);
    IOLockLock(gDp.lock);
    DpPhy::readAuxDbg(&phyPd, &phyOv, &phyMd, &phyTc, &auxCbcr, &linkDiv);
    DpScanout::readHwDiag(dhw);
    if (gDp.mapped) clkAct = rd(kAhb + kRegClkActive);
    snprintf(buf, sizeof(buf),
             "stage=%d err=%d hw=0x%08x alt=(cnt=%u port=%u orient=%u mux=%u svid=0x%04x pin=%u hpd=%u irq=%u) "
             "wcd=(rc=%d err=%x aux=%d usb=%d regs=%02x/%02x/%02x/%02x) "
             "phy=(aux=%d pll=%d dp4=%d) auxdbg=(rc=%d int=%x st=%x py=%x pd=%x ov=%x md=%x tc=%x ac=%x ld=%x ca=%x rev=%d af=%d) "
             "dpcd=(%02x,%02x,%02x br=%d/%uk s205=%02x) tr=(r=%u st=%02x.%02x.%02x.%02x.%02x.%02x ml=%x i2=%x) "
             "edid=(len=%u mfg=%s name=%s modes=%u act=%ux%u@%u pclk=%ukHz native=%ux%u rateQ16=%u) "
             "link=(%ux%uMbps sw=%u pre=%u) bist=%d "
             "dpu=(active=%d dual=%d frames=%u flips=%u errs=%u pctl=%x g=%x fl=%x fp=%x ln=%u a=%x op=%x) "
             "ext=(conn=%u %ux%u@%u tid=%u ok=%u rej=%u/%u flip=%u ret=%u vs=%u hp=%u irq=%u p=%u/%u/%u/%u px=%u/%u:%08x/%08x) "
             "stream=(id=%u fm=%d tpg=%d hold=%d first=%d event=%d ready=%d rxValid=%d latch=%u failed=%u timeout=%u) "
             "train=(attempts=%u resets=%u tps1Timeouts=%u)",
             gDp.stage, gDp.lastErr, gDp.hwVersion,
             gDp.altNotifyCount, gDp.port, gDp.orientation, gDp.muxCtrl, gDp.svid,
             gDp.pinAssignment, gDp.hpdState, gDp.hpdIrq,
             Wcd939x::gWcd.lastRc, Wcd939x::gWcd.lastErrStatus,
             Wcd939x::gWcd.auxEnabled ? 1 : 0, Wcd939x::gWcd.usbEnabled ? 1 : 0,
             Wcd939x::gWcd.dbgEn, Wcd939x::gWcd.dbgSel0, Wcd939x::gWcd.dbgFunc, Wcd939x::gWcd.dbgCntl,
             DpPhy::gPhy.auxReady ? 1 : 0, DpPhy::gPhy.pllReady ? 1 : 0, DpPhy::gPhy.dpOnly4Lane ? 1 : 0,
             gDp.lastAuxRc, gDp.lastAuxInt, gDp.lastAuxSt, gDp.lastPhyAuxSt,
             phyPd, phyOv, phyMd, phyTc, auxCbcr, linkDiv, clkAct,
             gDp.effectiveRev ? 1 : 0, gDp.autoFlipped ? 1 : 0,
             gDp.dpcd[0], gDp.dpcd[1], gDp.dpcd[2],
             gDp.isBranchConverter ? 1 : 0, gDp.sinkMaxTmdsKhz, gDp.sinkSync205,
             gDp.lastLinkRateTry, gDp.lastTrainSt[0], gDp.lastTrainSt[1], gDp.lastTrainSt[2],
             gDp.lastTrainSt[3], gDp.lastTrainSt[4], gDp.lastTrainSt[5], gDp.lastMlReady, gDp.lastIntr2,
             gDp.edidLen, gDp.mfg[0] ? gDp.mfg : "none", gDp.monitorName[0] ? gDp.monitorName : "none",
             gDp.modeCount, gDp.activeMode.h_active, gDp.activeMode.v_active,
             gDp.activeMode.refresh_hz, gDp.activeMode.pixel_clock_khz,
             gDp.nativeMode.h_active, gDp.nativeMode.v_active,
             gDp.activeModeValid ? tb710fuDpCadence(gDp.activeMode).hzQ16 : 0u,
             gDp.trainedLanes, gDp.trainedRateMbps, gDp.swingLvl, gDp.preLvl,
             gDp.bistActive ? 1 : 0,
             DpScanout::isActive() ? 1 : 0, DpScanout::gScanout.dual ? 1 : 0,
             DpScanout::frameCount(), DpScanout::gScanout.liveFlips, DpScanout::gScanout.dmaErrs,
             DpScanout::gScanout.panelCtlMask, DpScanout::gScanout.ownerGuardMask,
             dhw[0], dhw[1], dhw[3], dhw[4], dhw[5],
             ext[0], ext[1], ext[2], ext[3], ext[4], ext[5], ext[6], ext[7],
             ext[8], ext[9], ext[10], ext[11], tb710fu_ext_vblank_count(),
             ext[18], ext[16], ext[17], ext[19],
             ext[12], ext[13], ext[14], ext[15],
             gDp.streamAttempt, gDp.forceMode, gDp.bistWanted, gDp.faultHold, gDp.firstFrame,
             (int)(gDp.lastIntr2 & 1u), (int)(gDp.stage == 5 && (gDp.lastMlReady & 1u)), gDp.sinkSyncValid,
             ext[20], ext[21], ext[22], gDp.trainingAttempts, gDp.clockedResets, gDp.tps1Timeouts);
    IOLockUnlock(gDp.lock);
    return sysctl_handle_string(oid, buf, sizeof(buf), req);
}

static int dpBistSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    IOLockLock(gDp.lock);
    int val = gDp.bistWanted ? 1 : 0;
    IOLockUnlock(gDp.lock);
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if (val < 0 || val > 1) return 22;
    IOLockLock(gDp.lock);
    gDp.bistWanted = (val != 0);
    gDp.faultHold = 0;
    gDp.retrainReq = true;
    gDp.workPending = true;
    IOLockWakeup(gDp.lock, &gDp.workPending, false);
    IOLockUnlock(gDp.lock);
    return 0;
}

static int dpRetrainSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    int val = 0;
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if (val < 0 || val > 2) return 22;
    if (val != 0) {
        IOLockLock(gDp.lock);
        gDp.faultHold = 0;
        if (val == 2) gDp.flipRevProbe = !gDp.flipRevProbe;
        else if (val == 1) gDp.flipRevProbe = false;
        gDp.hpdIrq = 0u;
        gDp.retrainReq = true;
        gDp.workPending = true;
        IOLockWakeup(gDp.lock, &gDp.workPending, false);
        IOLockUnlock(gDp.lock);
    }
    return 0;
}

// Select a source for the next nonblank swap. Keep MSA, pixel0_clk, LINK,
// HPD and WindowServer topology unchanged. Never retain a request over unplug.
static int dpPipeSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    IOLockLock(gDp.lock);
    const uint32_t stream = gDp.streamAttempt; // sysctl copy may sleep across a replug
    int val = DpScanout::gScanout.dock ? static_cast<int>(DpScanout::gScanout.requestedPipe) : 0;
    IOLockUnlock(gDp.lock);
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if (val != 2 && val != 4) return 22;
    IOLockLock(gDp.lock);
    int rc = 16; // EBUSY
    if (stream == gDp.streamAttempt && gDp.stage == 5 && gDp.mapped &&
        DpPhy::gPhy.linkClkOn && DpPhy::gPhy.pixelClkOn &&
        outputWantedLocked() && !gDp.bistActive && !gDp.bistWanted && !gDp.retrainReq &&
        !gDp.workPending && DpScanout::isActive() && !DpScanout::isStopping() &&
        DpScanout::gScanout.dock && !DpScanout::checkOwnership(false, val == 2 ? DpScanout::kDma2 : DpScanout::kDma4)) {
        DpScanout::gScanout.requestedPipe = static_cast<uint32_t>(val);
        rc = 0;
    }
    IOLockUnlock(gDp.lock);
    return rc;
}

// Native 60 Hz dock diagnostic, not DP TPG. 0 desktop, 1 wired bars,
// 2 SSPP solid magenta; +4 on linear buffers selects board 1:1 QoS.
// The next nonblank swap performs the transition. Never kick a second CTL
// flush behind IOMFB or take its gate while holding the DP lock.
static bool patternReadyLocked(uint32_t stream) {
    return stream == gDp.streamAttempt && gDp.stage == 5 && gDp.mapped &&
           DpPhy::gPhy.linkClkOn && DpPhy::gPhy.pixelClkOn && outputWantedLocked() &&
           !gDp.bistActive && !gDp.bistWanted && !gDp.retrainReq && !gDp.workPending &&
           DpScanout::isActive() && !DpScanout::isStopping() && DpScanout::gScanout.dock;
}

static int dpPatternSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    using namespace DpScanout;
    IOLockLock(gDp.lock);
    const uint32_t stream = gDp.streamAttempt;
    int val = static_cast<int>(gScanout.requestedPattern);
    IOLockUnlock(gDp.lock);
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if (val != 0 && val != 1 && val != 2 && val != 4 && val != 5) return 22;
    const uint32_t pattern = static_cast<uint32_t>(val);
    IOLockLock(gDp.lock);
    if (!patternReadyLocked(stream)) {
        IOLockUnlock(gDp.lock);
        return 16;
    }
    BarsBuffer candidate = {};
    int rc = 0;
    if ((pattern & kSourceMask) == kBars && !gScanout.barsIova) {
        const uint32_t w = gScanout.outW, h = gScanout.outH;
        IOLockUnlock(gDp.lock);
        const bool ready = candidate.prepare(w, h);
        IOLockLock(gDp.lock);
        if (!patternReadyLocked(stream) || gScanout.outW != w || gScanout.outH != h) {
            rc = 16;
        } else if (!gScanout.barsIova) {
            if (!ready) rc = 12;
            else if (!(DpScanout::native_ufs_dpu_state >> 31)) rc = 5;
            else {
                const uint32_t iova = DpScanout::native_ufs_dpu_map(kBarsSlot, candidate.pages, candidate.count);
                if (!iova) rc = 5;
                else {
                    gScanout.bars.memory = candidate.memory;
                    gScanout.bars.stride = candidate.stride;
                    gScanout.barsIova = iova;
                    candidate.memory = nullptr;
                }
            }
        }
    }
    if (!rc) gScanout.requestedPattern = pattern;
    IOLockUnlock(gDp.lock);
    candidate.release();
    return rc;
}

static int dpModeSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    IOLockLock(gDp.lock);
    int val = gDp.forceMode;
    IOLockUnlock(gDp.lock);
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if ((val < 0 || val > 4) && val != 11 && val != 12) return 22;
    IOLockLock(gDp.lock);
    gDp.forceMode = val;
    gDp.faultHold = 0;
    gDp.hpdIrq = 0u;
    gDp.retrainReq = true;
    gDp.workPending = true;
    IOLockWakeup(gDp.lock, &gDp.workPending, false);
    IOLockUnlock(gDp.lock);
    return 0;
}

/* Read the generator actually driving this stream, not the requested MSA.
 * The worker clears stage before OUT, while old mappings can still exist. */
static void readStreamPeriodsLocked(uint32_t &line, uint32_t &frame) {
    line = frame = 0u;
    if (gDp.stage != 5 || !gDp.mapped || !DpPhy::gPhy.linkClkOn || !DpPhy::gPhy.pixelClkOn) return;
    if (gDp.bistActive) {
        line = rd(kP0 + kRegIntfHsyncCtl) >> 16;
        frame = rd(kP0 + kRegIntfVsyncPerF0);
    } else if (DpScanout::gScanout.mapped && DpScanout::isActive() && !DpScanout::isStopping()) {
        line = DpScanout::rd(DpScanout::kIntf0 + DpScanout::kIntfHsyncCtl) >> 16;
        frame = DpScanout::rd(DpScanout::kIntf0 + DpScanout::kIntfVsyncPerF0);
    }
}

// The diag sysctl shares gDp.lock with flips and plug handling. It must not
// run a training retry loop per register if the adapter stops responding.
// Fail fast on timeout, allow one DEFER, and mark unread groups explicitly.
struct DiagDpcd {
    uint8_t caps[10], lcfg[9], post[8], pwr;
    unsigned valid;
    int rc;

    void read(unsigned bit, uint32_t addr, uint8_t *out, uint32_t size) {
        if (rc) return;
        int n = auxTransferOnce(true, true, addr, out, size, false, false);
        if (n == -11) {
            IODelay(1000);
            n = auxTransferOnce(true, true, addr, out, size, false, false);
        }
        if (n == static_cast<int>(size)) valid |= bit;
        else rc = n < 0 ? n : -5;
    }

    void sampleLocked() {
        if (!pluggedLocked() || gDp.workPending || gDp.retrainReq) {
            rc = -11;
            return;
        }
        // Read live status first. Never cache link, sink status or D0/D3.
        read(1u, 0x200u, post, sizeof(post));
        read(2u, 0x100u, lcfg, sizeof(lcfg));
        read(4u, 0x600u, &pwr, 1u);
        if (rc) return;
        // Capabilities 0x005..0x00e are part of the training snapshot.
        // An HPD IRQ can keep the link up but change the downstream port.
        if (gDp.stage >= 4 && gDp.dpcd[0] && gDp.dpcdNotifyCount == gDp.altNotifyCount) {
            memcpy(caps, gDp.dpcd + 5, sizeof(caps));
            valid |= 8u;
        } else {
            read(8u, 5u, caps, sizeof(caps));
        }
    }
};

static int dpDiagSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    char buf[1536];
    DiagDpcd diag{};
    uint32_t c[12] = {};
    IOLockLock(gDp.lock);
    DpPhy::readClockDbg(c);
    if (gDp.mapped && DpPhy::gPhy.auxReady && DpPhy::gPhy.linkClkOn) {
        diag.sampleLocked();
        const auto *ds = diag.caps;
        const auto *lcfg = diag.lcfg;
        const auto *post = diag.post;
        const uint32_t p0Bist = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegBistEnable) : 0u;
        const uint32_t p0Te   = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegTimingEngineEn) : 0u;
        const uint32_t p0Ic   = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegIntfConfig) : 0u;
        const uint32_t p0Tpg  = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegTpgMainCtrl) : 0u;
        const uint32_t p0Tcfg = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegTpgVideoCfg) : 0u;
        const uint32_t p0Dto  = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegDscDto) : 0u;
        const uint32_t p0Sc   = DpPhy::gPhy.pixelClkOn ? rd(kP0 + kRegStreamCfg) : 0u;
        uint32_t line, frame;
        readStreamPeriodsLocked(line, frame);
        const auto px = DpPhy::gPhy.pixelClkOn && gDp.stage == 5 && !gDp.bistActive
                        ? DpScanout::pixelDiag() : DpScanout::PixelDiag{};
        snprintf(buf, sizeof(buf),
                 "fm=%d mode=(%u,%u,%u,%u %u,%u,%u,%u hn=%u vn=%u) "
                 "dpcd=(ds=%02x.%02x.%02x.%02x ri=%02x pwr=%02x lcfg=%02x.%02x.%02x/%02x.%02x "
                 "post=%02x.%02x.%02x.%02x.%02x.%02x.%02x.%02x) "
                 "lnk=(mc=%x sc=%x cc=%x m=%u n=%u tot=%x st=%x swp=%x act=%x misc=%x vb=%x vb2=%x lm=%x mr=%x tu=%x) "
                 "p0=(bist=%x te=%x ic=%x tpg=%x tcfg=%x dto=%x sc=%x) "
                 "period=(line=%u frame=%u) ahb=(cc=%x ca=%x i1=%x i2=%x) "
                 "cc=(p0=%x/%x m=%u n=%x d=%x cb=%x l=%x/%x div=%x lcb=%x icb=%x acb=%x) "
                 "pipe=(dma=%u req=%u inherited=%x/%x fmt=%x stride=%u fetch=%x ext=%x/%x mux=%x) "
                 "misr=(frame=%u valid=%x lm4=%08x intf0=%08x) "
                 "pattern=(want=%u applied=%u addr=%08x color=%08x qos=%x safe=%x creq=%08x%08x) "
                 "split=(merge=%x route5=%x addr5=%08x x5=%u size=%x/%x lm5=%08x "
                 "fault=%x repairs=%u rollbacks=%u cause=%d) auxdiag=(valid=%x rc=%d)",
                 gDp.forceMode,
                 gDp.activeMode.h_active, gDp.activeMode.h_blank, gDp.activeMode.h_front_porch, gDp.activeMode.h_sync_width,
                 gDp.activeMode.v_active, gDp.activeMode.v_blank, gDp.activeMode.v_front_porch, gDp.activeMode.v_sync_width,
                 gDp.activeMode.h_sync_neg, gDp.activeMode.v_sync_neg,
                 ds[0], ds[1], ds[2], ds[3], ds[9], diag.pwr,
                 lcfg[0], lcfg[1], lcfg[2], lcfg[7], lcfg[8],
                 post[0], post[1], post[2], post[3], post[4], post[5], post[6], post[7],
                 rd(kLink + kRegMainlinkCtrl), rd(kLink + kRegStateCtrl), rd(kLink + kRegConfigCtrl),
                 rd(kLink + kRegSwMvid), rd(kLink + kRegSwNvid),
                 rd(kLink + kRegTotalHorVer), rd(kLink + kRegStartHorVer),
                 rd(kLink + kRegSyncWidthPol), rd(kLink + kRegActiveHorVer),
                 rd(kLink + kRegMisc1Misc0), rd(kLink + kRegValidBoundary),
                 rd(kLink + kRegValidBoundary2), rd(kLink + kRegLaneMapping),
                 rd(kLink + kRegMainlinkReady), rd(kLink + kRegTu),
                 p0Bist, p0Te, p0Ic, p0Tpg, p0Tcfg, p0Dto, p0Sc, line, frame,
                 rd(kAhb + kRegClkCtrl), rd(kAhb + kRegClkActive),
                 rd(kAhb + kRegIntrStatus), rd(kAhb + kRegIntrStatus2),
                 c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11],
                 px.pipe, px.request, px.beforeExcl, px.beforeMulti, px.format, px.stride,
                 px.fetch, px.ext2, px.ext4, px.mux, px.frame, px.valid, px.lm, px.intf,
                 px.requested, px.applied, px.addr, px.color, px.qos, px.safe, px.creqHi, px.creqLo,
                 px.merge, px.rightRoute, px.rightAddr, px.rightX, px.leftSize, px.rightSize, px.rightLm,
                 DpScanout::gScanout.lastRouteFault, DpScanout::gScanout.repairs,
                 gDp.rollbacks, gDp.rollbackReason, diag.valid, diag.rc);
    } else {
        snprintf(buf, sizeof(buf),
                 "idle stage=%d mapped=%d aux=%d lclk=%d pclk=%d "
                 "cc=(p0=%x/%x m=%u n=%x d=%x cb=%x l=%x/%x div=%x lcb=%x icb=%x acb=%x)",
                 gDp.stage, gDp.mapped ? 1 : 0, DpPhy::gPhy.auxReady ? 1 : 0,
                 DpPhy::gPhy.linkClkOn ? 1 : 0, DpPhy::gPhy.pixelClkOn ? 1 : 0,
                 c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11]);
    }
    IOLockUnlock(gDp.lock);
    return sysctl_handle_string(oid, buf, sizeof(buf), req);
}

static struct sysctl_oid gLastCrashOid = {};
static volatile int gLastCrashLiveMode = 0;

static int lastCrashSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    if (req->newptr) {
        char cmd[16] = {};
        const int err = sysctl_handle_string(oid, cmd, sizeof(cmd), req);
        if (err) return err;
        __atomic_store_n(&gLastCrashLiveMode, (cmd[0] == '1' || cmd[0] == 'l') ? 1 : 0, __ATOMIC_RELEASE);
        return 0;
    }
    constexpr size_t kOutCap = 8192u;
    char *buf = static_cast<char *>(IOMalloc(kOutCap));
    if (!buf) return ENOMEM;
    buf[0] = '\0';
    if (&tb710fu_crash_ring_copy != nullptr) {
        const int live = __atomic_load_n(&gLastCrashLiveMode, __ATOMIC_ACQUIRE);
        (void)tb710fu_crash_ring_copy(buf, kOutCap, live);
    } else {
        strlcpy(buf, "crash_ring=unavailable\n", kOutCap);
    }
    const int rc = sysctl_handle_string(oid, buf, kOutCap, req);
    IOFree(buf, kOutCap);
    return rc;
}

static void start() {
    if (gDp.started) return;

    /* Always expose kern.tb710fu_last_crash even if DP is disabled via tb710fu-dp=0 */
    gLastCrashOid.oid_parent = &sysctl__kern_children;
    gLastCrashOid.oid_number = OID_AUTO;
    gLastCrashOid.oid_kind = int(CTLTYPE_STRING | CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gLastCrashOid.oid_name = "tb710fu_last_crash";
    gLastCrashOid.oid_handler = lastCrashSysctl;
    gLastCrashOid.oid_fmt = "A";
    gLastCrashOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gLastCrashOid);

    unsigned dpEnable = 1u;
    (void)PE_parse_boot_argn("tb710fu-dp", &dpEnable, sizeof(dpEnable));
    unsigned dpDisable = 0u;
    (void)PE_parse_boot_argn("tb710fu-dp-disable", &dpDisable, sizeof(dpDisable));
    if (dpEnable == 0u || dpDisable != 0u) {
        gDp.disabled = true;
        printf("TB710FU DP: disabled by boot-arg (tb710fu-dp=%u tb710fu-dp-disable=%u)\n",
               dpEnable, dpDisable);
        return;
    }

    gDp.lock = IOLockAlloc();
    if (!gDp.lock) return;
    strlcpy(gDp.mfg, "DPX", sizeof(gDp.mfg));
    strlcpy(gDp.monitorName, "none", sizeof(gDp.monitorName));
    gDp.started = true;

    gDpStatusOid.oid_parent = &sysctl__kern_children;
    gDpStatusOid.oid_number = OID_AUTO;
    gDpStatusOid.oid_kind = int(CTLTYPE_STRING | CTLFLAG_RD | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpStatusOid.oid_name = "tb710fu_dp_status";
    gDpStatusOid.oid_handler = dpStatusSysctl;
    gDpStatusOid.oid_fmt = "A";
    gDpStatusOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpStatusOid);

    gDpBistOid.oid_parent = &sysctl__kern_children;
    gDpBistOid.oid_number = OID_AUTO;
    gDpBistOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpBistOid.oid_name = "tb710fu_dp_bist";
    gDpBistOid.oid_handler = dpBistSysctl;
    gDpBistOid.oid_fmt = "I";
    gDpBistOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpBistOid);

    gDpRetrainOid.oid_parent = &sysctl__kern_children;
    gDpRetrainOid.oid_number = OID_AUTO;
    gDpRetrainOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpRetrainOid.oid_name = "tb710fu_dp_retrain";
    gDpRetrainOid.oid_handler = dpRetrainSysctl;
    gDpRetrainOid.oid_fmt = "I";
    gDpRetrainOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpRetrainOid);

    gDpModeOid.oid_parent = &sysctl__kern_children;
    gDpModeOid.oid_number = OID_AUTO;
    gDpModeOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpModeOid.oid_name = "tb710fu_dp_mode";
    gDpModeOid.oid_handler = dpModeSysctl;
    gDpModeOid.oid_fmt = "I";
    gDpModeOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpModeOid);

    gDpPipeOid.oid_parent = &sysctl__kern_children;
    gDpPipeOid.oid_number = OID_AUTO;
    gDpPipeOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpPipeOid.oid_name = "tb710fu_dp_pipe";
    gDpPipeOid.oid_handler = dpPipeSysctl;
    gDpPipeOid.oid_fmt = "I";
    gDpPipeOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpPipeOid);

    gDpPatternOid.oid_parent = &sysctl__kern_children;
    gDpPatternOid.oid_number = OID_AUTO;
    gDpPatternOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpPatternOid.oid_name = "tb710fu_dp_pattern";
    gDpPatternOid.oid_handler = dpPatternSysctl;
    gDpPatternOid.oid_fmt = "I";
    gDpPatternOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpPatternOid);

    gDpDiagOid.oid_parent = &sysctl__kern_children;
    gDpDiagOid.oid_number = OID_AUTO;
    gDpDiagOid.oid_kind = int(CTLTYPE_STRING | CTLFLAG_RD | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpDiagOid.oid_name = "tb710fu_dp_diag";
    gDpDiagOid.oid_handler = dpDiagSysctl;
    gDpDiagOid.oid_fmt = "A";
    gDpDiagOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpDiagOid);

    thread_t th = nullptr;
    if (kernel_thread_start(dpWorker, nullptr, &th) == KERN_SUCCESS) {
        thread_deallocate(th);
    }
    printf("TB710FU DP: Alt-Mode controller ready (widebus + 4-lane + native external display)\n");
}

} // namespace DpCtrl

/* ---- Public C API consumed by Tb710fuExternalDisplay ----------------------- */
extern "C" {

void tb710fu_dp_set_hotplug_cb(Tb710fuDpHotplugCb cb, void *ctx,
                               Tb710fuDpRefFn retain_fn, Tb710fuDpRefFn release_fn) {
    if (!DpCtrl::gDp.lock) {
        DpCtrl::gDp.hotplugCb = cb;
        DpCtrl::gDp.hotplugCtx = ctx;
        DpCtrl::gDp.hotplugRetain = retain_fn;
        DpCtrl::gDp.hotplugRelease = release_fn;
        return;
    }
    IOLockLock(DpCtrl::gDp.lock);
    DpCtrl::gDp.hotplugCb = cb;
    DpCtrl::gDp.hotplugCtx = ctx;
    DpCtrl::gDp.hotplugRetain = retain_fn;
    DpCtrl::gDp.hotplugRelease = release_fn;
    DpCtrl::gDp.hotplugNotifiedPlug = false;
    DpCtrl::HotplugPending p = {};
    if (cb && DpCtrl::gDp.stage >= 4 && DpCtrl::outputWantedLocked() && !DpCtrl::gDp.bistWanted) {
        p = DpCtrl::takeHotplugNotificationLocked(true);
    }
    IOLockUnlock(DpCtrl::gDp.lock);
    DpCtrl::dispatchHotplugUnlocked(p);
}

void tb710fu_dp_clear_hotplug_cb(void *ctx) {
    if (!DpCtrl::gDp.lock) return;
    IOLockLock(DpCtrl::gDp.lock);
    if (!ctx || DpCtrl::gDp.hotplugCtx == ctx) {
        DpCtrl::gDp.hotplugCb = nullptr;
        DpCtrl::gDp.hotplugCtx = nullptr;
        DpCtrl::gDp.hotplugRetain = nullptr;
        DpCtrl::gDp.hotplugRelease = nullptr;
        DpCtrl::gDp.hotplugNotifiedPlug = false;
        DpCtrl::gDp.hotplugSeq++;
    }
    IOLockUnlock(DpCtrl::gDp.lock);
}

uint64_t tb710fu_dp_hotplug_token(void *ctx, bool plug) {
    if (!DpCtrl::gDp.lock) return 0ull;
    IOLockLock(DpCtrl::gDp.lock);
    const uint64_t tok = (DpCtrl::gDp.hotplugCtx == ctx && DpCtrl::gDp.hotplugNotifiedPlug == plug)
        ? DpCtrl::gDp.hotplugSeq : 0ull;
    IOLockUnlock(DpCtrl::gDp.lock);
    return tok;
}

bool tb710fu_dp_hotplug_token_current(void *ctx, uint64_t token) {
    if (!token || !DpCtrl::gDp.lock) return false;
    IOLockLock(DpCtrl::gDp.lock);
    const bool ok = (DpCtrl::gDp.hotplugCtx == ctx && DpCtrl::gDp.hotplugSeq == token);
    IOLockUnlock(DpCtrl::gDp.lock);
    return ok;
}

bool tb710fu_dp_is_connected(void) {
    if (!DpCtrl::gDp.lock) return false;
    IOLockLock(DpCtrl::gDp.lock);
    const bool ok = DpCtrl::gDp.stage >= 4 && DpCtrl::outputWantedLocked() && !DpCtrl::gDp.bistWanted;
    IOLockUnlock(DpCtrl::gDp.lock);
    return ok;
}

uint32_t tb710fu_dp_max_pclk_khz(void) {
    if (!DpCtrl::gDp.lock) return 0u;
    IOLockLock(DpCtrl::gDp.lock);
    const uint32_t p = DpCtrl::maxPclkForLinkKhz(DpCtrl::gDp.trainedLanes, DpCtrl::gDp.trainedRateMbps);
    IOLockUnlock(DpCtrl::gDp.lock);
    return p;
}

unsigned tb710fu_dp_get_modes(Tb710fuDpTiming *out, unsigned cap, Tb710fuDpTiming *native) {
    if (!out || !cap || !DpCtrl::gDp.lock) return 0u;
    IOLockLock(DpCtrl::gDp.lock);
    if (native) *native = DpCtrl::gDp.nativeMode;
    const unsigned n = (DpCtrl::gDp.modeCount < cap) ? DpCtrl::gDp.modeCount : cap;
    for (unsigned i = 0; i < n; ++i) out[i] = DpCtrl::gDp.modes[i];
    IOLockUnlock(DpCtrl::gDp.lock);
    return n;
}

bool tb710fu_dp_get_active_mode(Tb710fuDpTiming *out) {
    if (!out || !DpCtrl::gDp.lock) return false;
    IOLockLock(DpCtrl::gDp.lock);
    const bool ok = DpCtrl::gDp.activeModeValid;
    if (ok) *out = DpCtrl::gDp.activeMode;
    IOLockUnlock(DpCtrl::gDp.lock);
    return ok;
}

unsigned tb710fu_dp_get_edid(uint8_t *out, unsigned cap) {
    if (!out || !cap || !DpCtrl::gDp.lock) return 0u;
    IOLockLock(DpCtrl::gDp.lock);
    const unsigned n = (DpCtrl::gDp.edidLen < cap) ? DpCtrl::gDp.edidLen : cap;
    if (n) memcpy(out, DpCtrl::gDp.edidRaw, n);
    IOLockUnlock(DpCtrl::gDp.lock);
    return n;
}

void tb710fu_dp_get_identity(char mfg[4], uint16_t *product_id,
                             uint8_t *width_cm, uint8_t *height_cm, char name[16]) {
    if (!DpCtrl::gDp.lock) return;
    IOLockLock(DpCtrl::gDp.lock);
    if (mfg) strlcpy(mfg, DpCtrl::gDp.mfg, 4);
    if (product_id) *product_id = DpCtrl::gDp.productId;
    if (width_cm) *width_cm = DpCtrl::gDp.widthCm;
    if (height_cm) *height_cm = DpCtrl::gDp.heightCm;
    if (name) strlcpy(name, DpCtrl::gDp.monitorName, 16);
    IOLockUnlock(DpCtrl::gDp.lock);
}

void tb710fu_dp_stream_fault(int error) {
    using namespace DpCtrl;
    if (!gDp.lock) return;
    IOLockLock(gDp.lock);
    if (pluggedLocked() && gDp.hotplugNotifiedPlug && !gDp.retrainReq && !gDp.faultHold) {
        // Keep the precise reason (first frame / READY / stop), not just the
        // framebuffer's generic restart failure.
        gDp.faultHold = (gDp.stage < 0 && gDp.lastErr) ? gDp.lastErr : error;
        gDp.workPending = true;
        IOLockWakeup(gDp.lock, &gDp.workPending, false);
    }
    IOLockUnlock(gDp.lock);
}

// Caller holds gDp.lock and owns every mapping until the transaction returns.
// A failed drain is never permission to touch LINK clocks or to reuse a slot.
static bool startScanLocked(const Tb710fuDpTiming &mode, uint32_t addr, uint32_t stride,
                            bool solid, bool restart) {
    using namespace DpCtrl;
    if (DpScanout::isActive() && !DpScanout::stop()) {
        gDp.stage = -6;
        gDp.lastErr = -125;
        return false;
    }
    gDp.stage = 4;
    if (restart || !linkStillLockedLocked()) {
        powerDownSourceLocked(true);
        if (!trainLink(gDp.trainedRateMbps, gDp.trainedLanes, gDp.effectiveRev,
                       gDp.enhancedFraming, gDp.tps3Capable)) {
            gDp.stage = -4;
            return false;
        }
    }
    if (!programStreamLocked(mode, false, false)) return false;
    if (!DpScanout::start(mode, addr, stride, solid, singlePixelDock(mode)))
        return failStreamLocked(-127);
    return sendVideoLocked(mode, false);
}

bool tb710fu_dp_dpu_start(const Tb710fuDpTiming *mode, uint32_t iova,
                          uint32_t stride, bool solid_black) {
    using namespace DpCtrl;
    if (!mode || !gDp.lock || !iova || stride < mode->h_active * 4u || stride > 0xffffu ||
        uint64_t(stride) * mode->v_active > kMaxFrameBytes) return false;
    dpCrashMark("dp:dpu_start");
    IOLockLock(gDp.lock);
    const auto &s = DpScanout::gScanout;
    if (gDp.stage < 4 || !gDp.mapped || gDp.bistWanted || gDp.retrainReq ||
        !outputWantedLocked() || !matchesSelection(*mode) ||
        !modeFitsBudget(*mode, gDp.trainedLanes, gDp.trainedRateMbps)) {
        IOLockUnlock(gDp.lock);
        return false;
    }
    const bool active = DpScanout::isActive();
    const bool restore = active && gDp.stage == 5 && gDp.activeModeValid &&
                         !DpScanout::isStopping() && !s.appliedPattern && s.curIova;
    const auto previous = gDp.activeMode;
    const uint32_t oldAddr = s.curIova, oldStride = s.curStride, oldSafe = s.safeIova;
    const bool oldSolid = s.solid;
    const bool ok = startScanLocked(*mode, iova, stride, solid_black, active || gDp.dpuRestarting);
    if (!ok && restore && gDp.stage != -6 && !DpScanout::isActive() &&
        outputWantedLocked() && !gDp.retrainReq && !gDp.bistWanted) {
        // Exactly one attempt, without recursively entering the transaction.
        gDp.rollbackReason = gDp.lastErr;
        if (startScanLocked(previous, oldAddr, oldStride, oldSolid, true)) {
            DpScanout::gScanout.safeIova = oldSafe;
            ++gDp.rollbacks;
        }
    }
    IOLockUnlock(gDp.lock);
    return ok; // A restored old mode is NOT success for the requested mode.
}

// Power and mode callbacks run on the IOMFB gate, never in the vblank ISR.
// Wait for one *new* complete frame, allowing one bounded route repair.
bool tb710fu_dp_dpu_confirm(const Tb710fuDpTiming *mode) {
    using namespace DpCtrl;
    if (!mode || !mode->refresh_hz || !gDp.lock) return false;
    IOLockLock(gDp.lock);
    bool ok = false;
    if (gDp.stage == 5 && gDp.mapped && gDp.activeModeValid && sameTiming(*mode, gDp.activeMode) &&
        !gDp.bistActive && !gDp.retrainReq && outputWantedLocked() && DpScanout::isActive() &&
        !DpScanout::isStopping() && DpPhy::gPhy.linkClkOn && DpPhy::gPhy.pixelClkOn) {
        const uint32_t initial = DpScanout::frameCount();
        const uint32_t budget = 2000u / mode->refresh_hz + 6u;
        for (unsigned ms = 0; ms < budget; ++ms) {
            const bool ready = DpScanout::routeSettled();
            if (ready && initial != DpScanout::frameCount()) {
                ok = (rd(kLink + kRegMainlinkReady) & 1u) != 0;
                break;
            }
            IOSleep(1);
        }
    }
    IOLockUnlock(gDp.lock);
    return ok;
}

bool tb710fu_dp_dpu_flip(uint32_t iova, uint32_t stride, uint32_t width, uint32_t height,
                         bool solid_black, uint32_t *submitted_frame) {
    using namespace DpCtrl;
    if (!gDp.lock) return false;
    IOLockLock(gDp.lock);
    const bool ok = gDp.stage == 5 && !gDp.bistActive && !gDp.retrainReq &&
                    DpPhy::gPhy.pixelClkOn && outputWantedLocked() &&
                    DpScanout::flip(iova, stride, width, height, solid_black);
    // Capture the fence in the same clock/ownership epoch as the flush.
    if (ok && submitted_frame) *submitted_frame = DpScanout::frameCount();
    IOLockUnlock(gDp.lock);
    return ok;
}

bool tb710fu_dp_dpu_stop(void) {
    if (!DpCtrl::gDp.lock) return true;
    IOLockLock(DpCtrl::gDp.lock);
    const bool active = DpScanout::isActive();
    const bool ok = DpScanout::stop();
    if (!ok) {
        DpCtrl::gDp.stage = -6;
        DpCtrl::gDp.lastErr = -125;
    } else if (active && DpCtrl::gDp.mapped && DpPhy::gPhy.linkClkOn) {
        DpCtrl::stopSourceLocked();
        DpCtrl::gDp.dpuRestarting = true;
        if (DpCtrl::gDp.stage == 5) DpCtrl::gDp.stage = 4;
    }
    IOLockUnlock(DpCtrl::gDp.lock);
    return ok;
}

bool tb710fu_dp_dpu_is_active(void) {
    return DpScanout::isActive();
}

bool tb710fu_dp_dpu_latched_after(uint32_t submitted_frame, bool check_stall) {
    using namespace DpCtrl;
    if (!gDp.lock) return false;
    IOLockLock(gDp.lock);
    bool latched = false;
    if (gDp.stage == 5 && !gDp.bistActive && outputWantedLocked() && !gDp.retrainReq &&
        DpPhy::gPhy.pixelClkOn && DpScanout::isActive() && !DpScanout::isStopping()) {
        // The 1.5ms timer often fires before the first eligible vblank. Do not
        // inspect a partially latched route. After one period allow recovery
        // even with a stopped counter, but never signal a same-frame swap.
        const bool advanced = DpScanout::frameCount() != submitted_frame;
        if (advanced || check_stall) latched = DpScanout::routeSettled() && advanced;
    }
    IOLockUnlock(gDp.lock);
    return latched;
}

bool tb710fu_dp_set_sink_power(bool on) {
    if (!DpCtrl::gDp.lock) return false;
    IOLockLock(DpCtrl::gDp.lock);
    bool ok = false;
    if (DpCtrl::gDp.mapped && DpCtrl::gDp.stage >= 4) {
        const uint8_t val = on ? 0x01u : 0x02u; /* DPCD SET_POWER D0 / D3 */
        ok = (DpCtrl::auxDpcdWrite(0x00600u, &val, 1u) >= 0);
    }
    IOLockUnlock(DpCtrl::gDp.lock);
    return ok;
}

} // extern "C"
