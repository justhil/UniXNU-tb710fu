/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * TB710FU (SM8650) USB-C DisplayPort Alt-Mode controller driver (mdss_dp0 @ 0x0af54000).
 * Stage 1-3: PMIC GLINK AltMode reception -> QMP Combo DP PHY + DISP_CC DPTX0 clocks ->
 * MDSS DP0 AUX (DPCD + EDID) -> Link Training (CR + EQ) -> Mainlink Timing + Hardware BIST.
 */
#pragma once

#include "Tb710fuWcd939x.h"
#include "Tb710fuDpPhy.h"
#include "Tb710fuDpScanout.h"

namespace DpCtrl {

constexpr uint64_t kDpBase = 0x0af54000ULL;
constexpr uint32_t kDpBytes = 0x4000u;

/* Sub-block offsets within 0x0af54000 */
constexpr uint32_t kAhb = 0x0000u;
constexpr uint32_t kAux = 0x0200u;
constexpr uint32_t kLink = 0x1000u;
constexpr uint32_t kP0 = 0x2000u;

/* AHB registers */
constexpr uint32_t kRegHwVersion = 0x00u;
constexpr uint32_t kRegSwReset = 0x10u;
constexpr uint32_t kRegPhyCtrl = 0x14u;
constexpr uint32_t kRegClkCtrl = 0x18u;
constexpr uint32_t kRegClkActive = 0x1cu;
constexpr uint32_t kRegIntrStatus = 0x20u;
constexpr uint32_t kRegIntrStatus2 = 0x24u;

/* AUX registers (relative to kAux) */
constexpr uint32_t kRegAuxCtrl = 0x30u;
constexpr uint32_t kRegAuxData = 0x34u;
constexpr uint32_t kRegAuxTransCtrl = 0x38u;
constexpr uint32_t kRegTimeoutCount = 0x3cu;
constexpr uint32_t kRegAuxLimits = 0x40u;
constexpr uint32_t kRegAuxStatus = 0x44u;
constexpr uint32_t kRegAuxPhyIntClr = 0x4cu;
constexpr uint32_t kRegAuxPhyIntSt = 0xbcu;

/* Link registers (relative to kLink) */
constexpr uint32_t kRegMainlinkCtrl = 0x00u;
constexpr uint32_t kRegStateCtrl = 0x04u;
constexpr uint32_t kRegConfigCtrl = 0x08u;
constexpr uint32_t kRegSwMvid = 0x10u;
constexpr uint32_t kRegSwNvid = 0x18u;
constexpr uint32_t kRegTotalHorVer = 0x1cu;
constexpr uint32_t kRegStartHorVer = 0x20u;
constexpr uint32_t kRegSyncWidthPol = 0x24u;
constexpr uint32_t kRegActiveHorVer = 0x28u;
constexpr uint32_t kRegMisc1Misc0 = 0x2cu;
constexpr uint32_t kRegValidBoundary = 0x30u;
constexpr uint32_t kRegValidBoundary2 = 0x34u;
constexpr uint32_t kRegLaneMapping = 0x38u;
constexpr uint32_t kRegMainlinkReady = 0x40u;
constexpr uint32_t kRegTu = 0x4cu;

/* P0 stream registers (relative to kP0) */
constexpr uint32_t kRegBistEnable = 0x00u;
constexpr uint32_t kRegTimingEngineEn = 0x10u;
constexpr uint32_t kRegIntfConfig = 0x14u;
constexpr uint32_t kRegIntfHsyncCtl = 0x18u;
constexpr uint32_t kRegIntfVsyncPerF0 = 0x1cu;
constexpr uint32_t kRegIntfVsyncPerF1 = 0x20u;
constexpr uint32_t kRegIntfVsyncPwF0 = 0x24u;
constexpr uint32_t kRegIntfVsyncPwF1 = 0x28u;
constexpr uint32_t kRegIntfDispVStartF0 = 0x2cu;
constexpr uint32_t kRegIntfDispVStartF1 = 0x30u;
constexpr uint32_t kRegIntfDispVEndF0 = 0x34u;
constexpr uint32_t kRegIntfDispVEndF1 = 0x38u;
constexpr uint32_t kRegIntfActVStartF0 = 0x3cu;
constexpr uint32_t kRegIntfActVStartF1 = 0x40u;
constexpr uint32_t kRegIntfActVEndF0 = 0x44u;
constexpr uint32_t kRegIntfActVEndF1 = 0x48u;
constexpr uint32_t kRegIntfDispHctl = 0x4cu;
constexpr uint32_t kRegIntfActHctl = 0x50u;
constexpr uint32_t kRegIntfPolCtl = 0x58u;
constexpr uint32_t kRegTpgMainCtrl = 0x60u;
constexpr uint32_t kRegTpgVideoCfg = 0x64u;
constexpr uint32_t kRegDscDto = 0x7cu;       /* MMSS_DP_DSC_DTO */
constexpr uint32_t kRegAsyncFifoCfg = 0x88u; /* MMSS_DP_ASYNC_FIFO_CONFIG */

/* INTR_STATUS bits */
constexpr uint32_t kIntrAuxDone = 1u << 3;
constexpr uint32_t kIntrWrongAddr = 1u << 6;
constexpr uint32_t kIntrTimeout = 1u << 9;
constexpr uint32_t kIntrNackDefer = 1u << 12;
constexpr uint32_t kIntrWrongCnt = 1u << 15;
constexpr uint32_t kIntrI2cNack = 1u << 18;
constexpr uint32_t kIntrI2cDefer = 1u << 21;
constexpr uint32_t kIntrAuxErr = 1u << 27;
constexpr uint32_t kIntrAuxAll = kIntrAuxDone | kIntrWrongAddr | kIntrTimeout |
                                 kIntrNackDefer | kIntrWrongCnt | kIntrI2cNack |
                                 kIntrI2cDefer | kIntrAuxErr;

struct ModeTiming {
    uint32_t pclkKhz;
    uint32_t hActive, hBlank, hFront, hSync;
    uint32_t vActive, vBlank, vFront, vSync;
    uint32_t refreshHz;
    bool hSyncNeg, vSyncNeg;
    bool valid;
};

struct State {
    MmioRegion dp;
    IOLock *lock;
    bool started;
    bool mapped;
    bool workPending;
    bool retrainReq;
    bool bistWanted;
    bool bistActive;
    bool scanoutWanted;
    bool scanoutActive;
    int forceMode; /* 0=auto EDID, 1=1920x1080@60, 2=1280x720@60 */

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
    int stage; /* 0=idle, 1=aux, 2=dpcd, 3=edid, 4=trained, 5=video/bist, <0=error */
    int lastErr;
    uint8_t dpcd[16];
    uint8_t edid[128];
    uint8_t edidExt[128];
    bool edidValid;
    bool edidExtValid;
    char monitorName[16];
    ModeTiming mode;
    uint32_t trainedRateMbps;
    uint32_t trainedLanes;
    uint8_t swingLvl;
    uint8_t preLvl;

    /* Live AUX & Link Training diagnostics */
    bool flipRevProbe;
    bool effectiveRev;
    int lastAuxRc;
    uint32_t lastAuxInt;
    uint32_t lastAuxSt;
    uint32_t lastPhyAuxSt;
    uint8_t lastTrainSt[6];
    uint32_t lastMlReady;
    uint32_t lastLinkRateTry;
    uint32_t lastIntr2;
};

static State gDp = {};
static struct sysctl_oid gDpStatusOid;
static struct sysctl_oid gDpBistOid;
static struct sysctl_oid gDpRetrainOid;
static struct sysctl_oid gDpScanoutOid;
static struct sysctl_oid gDpModeOid;
static struct sysctl_oid gDpDiagOid;

static inline uint32_t rd(uint32_t off) { return gDp.dp.va[off / 4u]; }
static inline void wr(uint32_t off, uint32_t v) { gDp.dp.va[off / 4u] = v; barrier(); }

static void auxClearHwIrq() {
    (void)rd(kAux + kRegAuxPhyIntSt);
    wr(kAux + kRegAuxPhyIntClr, 0x1fu);
    wr(kAux + kRegAuxPhyIntClr, 0x9fu);
    wr(kAux + kRegAuxPhyIntClr, 0x00u);
    /* Ack any latched AUX bits in REG_DP_INTR_STATUS (ack bit is status bit << 1) */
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
        if (i == 0u) reg |= 0x80000000u; /* INDEX_WRITE, index=0 */
        wr(kAux + kRegAuxData, reg);
    }

    wr(kAux + kRegAuxTransCtrl, 0u);
    auxClearHwIrq();

    uint32_t ctrl = 0x200u; /* GO */
    if (!native) {
        ctrl |= 0x100u; /* I2C */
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
    gDp.lastPhyAuxSt = rd(kAux + kRegAuxPhyIntSt);
    wr(kAux + kRegAuxTransCtrl, ctrl & ~0x200u);
    if (st) wr(kAhb + kRegIntrStatus, st << 1);

    if (!st || (st & kIntrTimeout)) { gDp.lastAuxRc = -60; return -60; }
    if (st & (kIntrAuxErr | kIntrWrongAddr | kIntrWrongCnt)) {
        auxClearHwIrq();
        gDp.lastAuxRc = -5;
        return -5;
    }
    if (st & (kIntrNackDefer | kIntrI2cDefer)) { gDp.lastAuxRc = -11; return -11; } /* retryable DEFER */
    if (st & kIntrI2cNack) { gDp.lastAuxRc = -6; return -6; }
    if (!(st & kIntrAuxDone)) { gDp.lastAuxRc = -5; return -5; }
    gDp.lastAuxRc = (int)size;

    if (isRead) {
        wr(kAux + kRegAuxData, 0x80000001u); /* INDEX_WRITE | READ */
        (void)rd(kAux + kRegAuxData);        /* discard first dummy read */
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
    uint8_t offset = (uint8_t)(blockIndex * 128u);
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

static bool parseDtd(const uint8_t d[18], ModeTiming &m) {
    memset(&m, 0, sizeof(m));
    const uint32_t pclk10k = (uint32_t)d[0] | ((uint32_t)d[1] << 8);
    if (pclk10k == 0u) return false;
    if (d[17] & 0x80u) return false; /* skip interlaced */
    m.pclkKhz = pclk10k * 10u;
    m.hActive = (uint32_t)d[2] | (((uint32_t)d[4] & 0xf0u) << 4);
    m.hBlank = (uint32_t)d[3] | (((uint32_t)d[4] & 0x0fu) << 8);
    m.vActive = (uint32_t)d[5] | (((uint32_t)d[7] & 0xf0u) << 4);
    m.vBlank = (uint32_t)d[6] | (((uint32_t)d[7] & 0x0fu) << 8);
    m.hFront = (uint32_t)d[8] | (((uint32_t)d[11] & 0xc0u) << 2);
    m.hSync = (uint32_t)d[9] | (((uint32_t)d[11] & 0x30u) << 4);
    m.vFront = ((uint32_t)d[10] >> 4) | (((uint32_t)d[11] & 0x0cu) << 2);
    m.vSync = ((uint32_t)d[10] & 0x0fu) | (((uint32_t)d[11] & 0x03u) << 4);
    m.hSyncNeg = (d[17] & 0x02u) == 0u;
    m.vSyncNeg = (d[17] & 0x04u) == 0u;
    const uint64_t totalPx = (uint64_t)(m.hActive + m.hBlank) * (uint64_t)(m.vActive + m.vBlank);
    if (m.hActive < 640u || m.vActive < 480u || m.hActive > 3840u || m.vActive > 2160u || totalPx == 0u) {
        return false;
    }
    m.refreshHz = (uint32_t)(((uint64_t)m.pclkKhz * 1000ULL + totalPx / 2ULL) / totalPx);
    m.valid = (m.refreshHz >= 24u && m.refreshHz <= 144u);
    return m.valid;
}

static bool modeFitsLink(const ModeTiming &m, uint32_t lanes, uint32_t rateMbps) {
    if (!m.valid || lanes == 0u || rateMbps == 0u) return false;
    /* Effective 8b/10b link bandwidth in kbps = lanes * rateMbps * 800; keep 95% headroom */
    const uint64_t reqKbps = (uint64_t)m.pclkKhz * 24ULL;
    const uint64_t maxKbps = (uint64_t)lanes * (uint64_t)rateMbps * 800ULL * 95ULL / 100ULL;
    return reqKbps <= maxKbps;
}

static ModeTiming makeCeaMode(uint32_t vic) {
    ModeTiming m = {};
    switch (vic) {
    case 97u: /* 3840x2160@60 CTA */
        m = {594000u, 3840u, 560u, 176u, 88u, 2160u, 90u, 8u, 10u, 60u, false, false, true};
        break;
    case 95u: /* 3840x2160@30 CTA */
        m = {297000u, 3840u, 560u, 176u, 88u, 2160u, 90u, 8u, 10u, 30u, false, false, true};
        break;
    case 16u: /* 1920x1080@60 CTA */
        m = {148500u, 1920u, 280u, 88u, 44u, 1080u, 45u, 4u, 5u, 60u, false, false, true};
        break;
    case 4u: /* 1280x720@60 CTA */
        m = {74250u, 1280u, 370u, 110u, 40u, 720u, 30u, 5u, 5u, 60u, false, false, true};
        break;
    default:
        break;
    }
    return m;
}

static bool isBetterCandidate(const ModeTiming &cand, const ModeTiming &best) {
    if (!cand.valid) return false;
    if (!best.valid) return true;
    const bool cand60 = (cand.refreshHz >= 55u);
    const bool best60 = (best.refreshHz >= 55u);
    if (cand60 != best60) return cand60; /* prefer 60Hz+ over 30Hz */
    const uint64_t candArea = (uint64_t)cand.hActive * (uint64_t)cand.vActive;
    const uint64_t bestArea = (uint64_t)best.hActive * (uint64_t)best.vActive;
    if (candArea != bestArea) return candArea > bestArea;
    return cand.refreshHz > best.refreshHz;
}

static void parseEdidName(const uint8_t e[128], char nameOut[16]) {
    strlcpy(nameOut, "DP-Monitor", 16);
    for (int off = 54; off <= 108; off += 18) {
        if (e[off] == 0 && e[off + 1] == 0 && e[off + 2] == 0 && e[off + 3] == 0xfc) {
            int j = 0;
            for (int k = 0; k < 13 && j < 15; ++k) {
                char c = (char)e[off + 5 + k];
                if (c == '\n' || c == '\r' || c == '\0') break;
                if (c >= 32 && c < 127) nameOut[j++] = c;
            }
            while (j > 0 && nameOut[j - 1] == ' ') --j;
            if (j > 0) nameOut[j] = '\0';
        }
    }
}

static ModeTiming selectModeForLink(const uint8_t e0[128], bool extValid, const uint8_t e1[128],
                                    uint32_t lanes, uint32_t rateMbps) {
    ModeTiming best = {};
    ModeTiming firstDtd = {};

    /* 1. Block 0 DTDs (4 slots @ 54, 72, 90, 108) */
    for (int off = 54; off <= 108; off += 18) {
        ModeTiming cand = {};
        if (!parseDtd(e0 + off, cand)) continue;
        if (!firstDtd.valid) firstDtd = cand;
        if (modeFitsLink(cand, lanes, rateMbps) && isBetterCandidate(cand, best)) {
            best = cand;
        }
    }

    /* 2. Block 1 CEA-861 extension: Video Data Block VICs + DTDs */
    if (extValid && e1[0] == 0x02u && e1[1] >= 0x03u) {
        const uint32_t dtdOff = e1[2];
        if (dtdOff > 4u && dtdOff <= 127u) {
            uint32_t p = 4u;
            while (p < dtdOff) {
                const uint8_t hdr = e1[p++];
                const uint8_t tag = (hdr >> 5) & 0x07u;
                const uint8_t len = hdr & 0x1fu;
                if (p + len > dtdOff) break;
                if (tag == 2u) { /* Video Data Block */
                    for (uint32_t i = 0; i < len; ++i) {
                        const uint8_t vic = e1[p + i] & 0x7fu;
                        const ModeTiming cand = makeCeaMode(vic);
                        if (modeFitsLink(cand, lanes, rateMbps) && isBetterCandidate(cand, best)) {
                            best = cand;
                        }
                    }
                }
                p += len;
            }
        }
        if (dtdOff >= 4u) {
            for (uint32_t off = dtdOff; off + 18u <= 127u; off += 18u) {
                ModeTiming cand = {};
                if (!parseDtd(e1 + off, cand)) continue;
                if (modeFitsLink(cand, lanes, rateMbps) && isBetterCandidate(cand, best)) {
                    best = cand;
                }
            }
        }
    }

    /* 3. Standard CEA fallback if all EDID native DTDs exceed current link bandwidth
     *    (e.g. 4K60-only DTD on a 2-lane HBR2 USB3+HDMI combo dock). */
    if (!best.valid) {
        const ModeTiming f1080 = makeCeaMode(16u);
        const ModeTiming f720 = makeCeaMode(4u);
        if (modeFitsLink(f1080, lanes, rateMbps)) return f1080;
        if (modeFitsLink(f720, lanes, rateMbps)) return f720;
        if (firstDtd.valid) return firstDtd;
        return f1080;
    }
    return best;
}

static bool crDone(const uint8_t st[6], uint32_t lanes) {
    for (uint32_t i = 0; i < lanes; ++i) {
        const uint8_t b = (st[i / 2u] >> ((i & 1u) * 4u)) & 0x0fu;
        if ((b & 0x01u) == 0u) return false;
    }
    return true;
}

static bool eqDone(const uint8_t st[6], uint32_t lanes) {
    if ((st[2] & 0x01u) == 0u) return false; /* INTERLANE_ALIGN_DONE */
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
    /* Match mainline msm_dp_ctrl_set_pattern_state_bit(): clear STATE_CTRL first,
     * assert BIT(stateBit-1), then poll DP_MAINLINK_READY & (BIT(stateBit-1) << 3). */
    const uint32_t patBit = 1u << (stateBit - 1u);
    const uint32_t readyBit = patBit << 3;
    wr(kLink + kRegStateCtrl, 0u);
    wr(kLink + kRegStateCtrl, patBit);
    for (unsigned i = 0; i < 400u; ++i) {
        const uint32_t ml = rd(kLink + kRegMainlinkReady);
        gDp.lastMlReady = ml;
        if (ml & readyBit) return true;
        IODelay(50);
    }
    return false;
}

static int writeLaneLevels(uint32_t linkRateMbps, uint32_t lanes, uint8_t v, uint8_t p) {
    DpPhy::setSwingPre(linkRateMbps, v, p);
    uint8_t laneBuf[4];
    const uint8_t laneByte = (uint8_t)(v | (v >= 3u ? 0x04u : 0u) |
                                       (p << 3) | (p >= 3u ? 0x20u : 0u));
    for (uint32_t i = 0; i < lanes; ++i) laneBuf[i] = laneByte;
    return auxDpcdWrite(0x00103u, laneBuf, lanes);
}

static bool trainLink(uint32_t linkRateMbps, uint32_t lanes, bool reverse, bool enhanced, bool tps3) {
    gDp.lastLinkRateTry = linkRateMbps;
    memset(gDp.lastTrainSt, 0, sizeof(gDp.lastTrainSt));
    gDp.lastMlReady = 0u;

    /* Never write kLink registers before DpPhy::configureLink() enables DPTX0_LINK_CLK;
     * on SM8650 writing 0xaf55004 while DPTX0_LINK_CLK is gated faults the MDSS NoC. */
    if (!DpPhy::configureLink(linkRateMbps, lanes, reverse)) {
        gDp.lastErr = -101;
        return false;
    }
    wr(kLink + kRegStateCtrl, 0u);

    /* Mainline msm_dp_ctrl_mainlink_enable(): RMW clear, reset pulse, enable | FB_BOUNDARY_SEL */
    uint32_t mlCtrl = rd(kLink + kRegMainlinkCtrl);
    mlCtrl &= ~(0x02u | 0x01u);
    wr(kLink + kRegMainlinkCtrl, mlCtrl);
    wr(kLink + kRegMainlinkCtrl, mlCtrl | 0x02u);
    IODelay(1000);
    wr(kLink + kRegMainlinkCtrl, mlCtrl);
    IODelay(200);
    wr(kLink + kRegMainlinkCtrl, mlCtrl | 0x01u | 0x02000000u); /* ENABLE | FB_BOUNDARY_SEL */

    /* Mainline msm_dp_ctrl_lane_mapping() + msm_dp_ctrl_config_ctrl_link/streams() */
    wr(kLink + kRegLaneMapping, 0xe4u); /* 0->0, 1->1, 2->2, 3->3 */
    uint32_t cfg = (2u << 13)            /* LSCLK_DIV: 1/4 LCLK */
                 | ((lanes - 1u) << 4)   /* NUM_OF_LANES */
                 | (1u << 8)             /* 8 bpc */
                 | 0x04u                 /* P_INTERLACED (progressive) */
                 | 0x02u                 /* STATIC_DYNAMIC_CN */
                 | 0x01u;                /* SYNC_ASYNC_CLK */
    if (enhanced) cfg |= 0x40u;          /* ENHANCED_FRAMING */
    wr(kLink + kRegConfigCtrl, cfg);

    /* Wake sink (SET_POWER = D0) */
    const uint8_t d0 = 0x01u;
    (void)auxDpcdWrite(0x00600u, &d0, 1u);
    IODelay(2000);

    /* Write LINK_BW_SET (0x100), LANE_COUNT_SET (0x101), DOWNSPREAD_CTRL (0x107),
     * and MAIN_LINK_CHANNEL_CODING_SET (0x108 = ANSI 8B/10B) per mainline dp_ctrl.c. */
    uint8_t linkCfg[2];
    linkCfg[0] = (uint8_t)(linkRateMbps / 270u); /* 0x06=1.62, 0x0a=2.7, 0x14=5.4, 0x1e=8.1 */
    linkCfg[1] = (uint8_t)(lanes | (enhanced ? 0x80u : 0x00u));
    if (auxDpcdWrite(0x00100u, linkCfg, 2u) < 0) {
        gDp.lastErr = -102;
        return false;
    }
    const uint8_t encoding[2] = {0x00u, 0x01u}; /* no SSC (PHY SSC off), DP_SET_ANSI_8B10B */
    (void)auxDpcdWrite(0x00107u, encoding, 2u);

    /* Stage 1: Clock Recovery (TPS1) — write 0x102 ONCE, then only update 0x103.. on retries */
    if (!setPatternStateBit(1u)) {
        gDp.lastErr = -110;
        return false;
    }
    const uint8_t pat1 = 0x21u; /* DP_LINK_SCRAMBLING_DISABLE | DP_TRAINING_PATTERN_1 */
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
        if (crDone(st, lanes)) {
            okCr = true;
            break;
        }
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

    /* Stage 2: Channel Equalization (TPS2 or TPS3) — clear STATE_CTRL, poll MAINLINK_READY,
     * write 0x102 ONCE without resetting 0x103, then only update 0x103.. on retries. */
    const bool useTps3 = tps3 && (linkRateMbps >= 5400u);
    const uint32_t eqStateBit = useTps3 ? 3u : 2u;
    const uint8_t eqPatDpcd = useTps3 ? 0x23u : 0x22u;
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
        if (!crDone(st, lanes)) {
            gDp.lastErr = -108;
            break;
        }
        if (eqDone(st, lanes)) {
            okEq = true;
            break;
        }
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

    /* End training per mainline dp_ctrl.c: clear DPCD 0x102, wait EQ delay,
     * clear STATE_CTRL to 0 (do NOT push idle prematurely — pushing idle breaks retrains
     * unless soft-reset and is skipped before on_stream). */
    const uint8_t patOff = 0x00u;
    (void)auxDpcdWrite(0x00102u, &patOff, 1u);
    IODelay(4000);
    wr(kLink + kRegStateCtrl, 0x00u);
    gDp.lastMlReady = rd(kLink + kRegMainlinkReady);

    gDp.trainedRateMbps = linkRateMbps;
    gDp.trainedLanes = lanes;
    gDp.swingLvl = v;
    gDp.preLvl = p;
    return true;
}

static bool selectActiveMode(ModeTiming &out) {
    if (gDp.forceMode == 1) {
        out = makeCeaMode(16u);
        return true;
    }
    if (gDp.forceMode == 2) {
        out = makeCeaMode(4u);
        return true;
    }
    if (gDp.edidValid) {
        out = selectModeForLink(gDp.edid, gDp.edidExtValid, gDp.edidExt,
                                gDp.trainedLanes, gDp.trainedRateMbps);
    } else {
        out = makeCeaMode(16u);
    }
    return out.valid;
}

static void ackIntr2VideoBits() {
    const uint32_t st = rd(kAhb + kRegIntrStatus2);
    const uint32_t mask = (1u << 0) | (1u << 3) | (1u << 6) | (1u << 9);
    if (st & mask) wr(kAhb + kRegIntrStatus2, (st & mask) << 1);
}

static bool linkStillLockedLocked() {
    if (!gDp.mapped || gDp.trainedLanes == 0u) return false;
    uint8_t st[6] = {};
    if (auxDpcdRead(0x00202u, st, 6u) < 0) return false;
    memcpy(gDp.lastTrainSt, st, 6u);
    return crDone(st, gDp.trainedLanes) && eqDone(st, gDp.trainedLanes);
}

static bool configureVideoOutput(const ModeTiming &m, bool enableBist, bool enableScanout) {
    if (!m.valid || gDp.trainedRateMbps == 0u || gDp.trainedLanes == 0u) return false;
    uint32_t pixM = 1u, pixN = 2u;
    if (!DpPhy::configurePixelClock(m.pclkKhz, gDp.trainedRateMbps, &pixM, &pixN)) {
        gDp.lastErr = -120;
        return false;
    }

    /* Mainline msm_dp_ctrl_on_stream(): lane mapping + SDE peripheral flush mode */
    wr(kLink + kRegLaneMapping, 0xe4u);
    wr(kLink + kRegMainlinkCtrl, rd(kLink + kRegMainlinkCtrl) | (3u << 23));

    const uint32_t hTotal = m.hActive + m.hBlank;
    const uint32_t vTotal = m.vActive + m.vBlank;
    const uint32_t hBack = (m.hBlank > m.hFront + m.hSync) ? (m.hBlank - m.hFront - m.hSync) : 16u;
    const uint32_t vBack = (m.vBlank > m.vFront + m.vSync) ? (m.vBlank - m.vFront - m.vSync) : 4u;
    const uint32_t hStart = m.hSync + hBack;
    const uint32_t vStart = m.vSync + vBack;

    /* Program DP link MSA timing registers */
    wr(kLink + kRegTotalHorVer, hTotal | (vTotal << 16));
    wr(kLink + kRegStartHorVer, hStart | (vStart << 16));
    const uint32_t pol = (m.hSyncNeg ? 0x8000u : 0u) | (m.vSyncNeg ? 0x80000000u : 0u);
    wr(kLink + kRegSyncWidthPol, m.hSync | (m.vSync << 16) | pol);
    wr(kLink + kRegActiveHorVer, m.hActive | (m.vActive << 16));
    wr(kLink + kRegMisc1Misc0, (1u << 5) | 0x01u); /* 8bpc RGB synchronous clock */

    /* Clear wide_bus (DATABUS_WIDEN BIT(4)) to match 1px/clk DPU INTF_0, clear DSC DTO & MST async FIFO */
    wr(kP0 + kRegIntfConfig, rd(kP0 + kRegIntfConfig) & ~(1u << 4));
    wr(kP0 + kRegAsyncFifoCfg, 0u);
    wr(kP0 + kRegDscDto, 0u);

    /* Phase-locked Software MVID / NVID matching mainline msm_dp_ctrl_config_msa() */
    uint32_t mvid = (pixM & 0xffffu) * 5u;
    uint32_t nvid = pixN;
    if (nvid > 0u && nvid < 0x8000u) {
        const uint32_t mult = 0x8000u / nvid;
        mvid *= mult;
        nvid *= mult;
    }
    if (gDp.trainedRateMbps == 5400u) nvid *= 2u;
    else if (gDp.trainedRateMbps == 8100u) nvid *= 3u;
    wr(kLink + kRegSwMvid, mvid);
    wr(kLink + kRegSwNvid, nvid);

    /* Transfer Unit (REG_DP_TU = tu_size_minus1 = 63, VALID_BOUNDARY = valid | (delay_start << 16))
     * plus exact 4-bit boundary moderation (REG_DP_VALID_BOUNDARY_2) when average valid symbols
     * per TU can be hit without excess FIFO drift (e.g. 1080p60 @ 2x5400 -> 26.4 = (2*27+3*26)/5). */
    const uint32_t lclkKhz = gDp.trainedRateMbps * 100u; /* symbol rate in kHz */
    const uint64_t num = (uint64_t)m.pclkKhz * 24ULL * 64ULL;
    const uint64_t den = (uint64_t)lclkKhz * 8ULL * (uint64_t)gDp.trainedLanes;
    uint32_t validSym = (uint32_t)((num + den - 1ULL) / den);
    if (validSym < 1u) validSym = 1u;
    if (validSym > 64u) validSym = 64u;
    uint32_t vb2 = 0u;
    if (validSym > 1u && (num % den) != 0ULL) {
        uint64_t bestErr = ~0ULL;
        uint32_t bestUp = 0u, bestLo = 0u;
        for (uint32_t up = 1u; up <= 15u; ++up) {
            for (uint32_t lo = 1u; lo <= 15u; ++lo) {
                const uint64_t lhs = (uint64_t)(up * validSym + lo * (validSym - 1u)) * den;
                const uint64_t rhs = num * (uint64_t)(up + lo);
                if (lhs < rhs) continue;
                const uint64_t err = (lhs - rhs) / (uint64_t)(up + lo);
                if (err < bestErr) {
                    bestErr = err;
                    bestUp = up;
                    bestLo = lo;
                    if (err == 0ULL) break;
                }
            }
            if (bestErr == 0ULL) break;
        }
        if (bestUp && bestLo) {
            vb2 = 1u | ((validSym - 1u) << 1) | (bestUp << 16) | (bestLo << 20);
        }
    }
    const uint32_t filler = (validSym < 64u) ? (64u - validSym) : 0u;
    const uint32_t extraLclk = (uint32_t)(((uint64_t)8u * (uint64_t)lclkKhz + m.pclkKhz - 1u) / m.pclkKhz);
    uint32_t delayStart = filler + extraLclk;
    const uint32_t maxHbpLclk = (uint32_t)(((uint64_t)hBack * (uint64_t)lclkKhz) / m.pclkKhz);
    if (maxHbpLclk > 8u && delayStart >= maxHbpLclk) delayStart = maxHbpLclk - 4u;
    if (delayStart > 1023u) delayStart = 1023u;
    wr(kLink + kRegValidBoundary, validSym | (delayStart << 16));
    wr(kLink + kRegTu, 63u); /* tu_size_minus1 */
    wr(kLink + kRegValidBoundary2, vb2);

    /* Reset P0 TPG/BIST before switching output mode */
    wr(kP0 + kRegTimingEngineEn, 0u);
    wr(kP0 + kRegTpgMainCtrl, 0u);
    wr(kP0 + kRegBistEnable, 0u);

    /* Also check whether the user changed mode while already trained: send a clean
     * 0x00 -> 0x80 STATE_CTRL edge after resetting P0 so DP0 latches the new timing. */
    wr(kLink + kRegStateCtrl, 0x00u);
    if (enableBist) {
        /* Exact mainline dp_panel.c:msm_dp_panel_tpg_enable() formulas, F1 clears,
         * polarity=0, and register write order. */
        DpScanout::stop();
        gDp.scanoutActive = false;
        const uint32_t dispVStart = vStart * hTotal + hStart;
        const uint32_t dispVEnd = (vStart + m.vActive) * hTotal - 1u - m.hFront;
        const uint32_t dispHctl = ((hStart + m.hActive - 1u) << 16) | hStart;
        wr(kP0 + kRegIntfHsyncCtl, (hTotal << 16) | m.hSync);
        wr(kP0 + kRegIntfVsyncPerF0, vTotal * hTotal);
        wr(kP0 + kRegIntfVsyncPwF0, m.vSync * hTotal);
        wr(kP0 + kRegIntfVsyncPerF1, 0u);
        wr(kP0 + kRegIntfVsyncPwF1, 0u);
        wr(kP0 + kRegIntfDispHctl, dispHctl);
        wr(kP0 + kRegIntfActHctl, 0u);
        wr(kP0 + kRegIntfDispVStartF0, dispVStart);
        wr(kP0 + kRegIntfDispVEndF0, dispVEnd);
        wr(kP0 + kRegIntfDispVStartF1, 0u);
        wr(kP0 + kRegIntfDispVEndF1, 0u);
        wr(kP0 + kRegIntfActVStartF0, 0u);
        wr(kP0 + kRegIntfActVEndF0, 0u);
        wr(kP0 + kRegIntfActVStartF1, 0u);
        wr(kP0 + kRegIntfActVEndF1, 0u);
        wr(kP0 + kRegIntfPolCtl, 0u);
        wr(kP0 + kRegTpgMainCtrl, 0x100u); /* CHECKERED_RECT_PATTERN */
        wr(kP0 + kRegTpgVideoCfg, 0x05u);  /* BPP_8BIT | RGB */
        wr(kP0 + kRegBistEnable, 0x01u);
        wr(kP0 + kRegTimingEngineEn, 0x01u);
        ackIntr2VideoBits();
        wr(kLink + kRegStateCtrl, 0x80u);  /* SEND_VIDEO */
        for (unsigned i = 0; i < 400u; ++i) {
            gDp.lastIntr2 = rd(kAhb + kRegIntrStatus2);
            if (gDp.lastIntr2 & 0x01u) break;
            IODelay(100);
        }
        gDp.lastMlReady = rd(kLink + kRegMainlinkReady);
        gDp.bistActive = true;
        gDp.stage = 5;
    } else if (enableScanout) {
        gDp.bistActive = false;
        if (DpScanout::start(m.hActive, m.hBlank, m.hFront, m.hSync,
                             m.vActive, m.vBlank, m.vFront, m.vSync,
                             m.hSyncNeg, m.vSyncNeg)) {
            ackIntr2VideoBits();
            wr(kLink + kRegStateCtrl, 0x80u); /* SEND_VIDEO from DPU INTF_0 */
            for (unsigned i = 0; i < 400u; ++i) {
                gDp.lastIntr2 = rd(kAhb + kRegIntrStatus2);
                if (gDp.lastIntr2 & 0x01u) break; /* DP_INTR_READY_FOR_VIDEO */
                IODelay(100);
            }
            gDp.lastMlReady = rd(kLink + kRegMainlinkReady);
            gDp.scanoutActive = true;
            gDp.stage = 5;
        } else {
            wr(kLink + kRegStateCtrl, 0x100u); /* PUSH_IDLE */
            gDp.scanoutActive = false;
            gDp.stage = 4;
            gDp.lastErr = -121;
            return false;
        }
    } else {
        DpScanout::stop();
        wr(kLink + kRegStateCtrl, 0x100u); /* PUSH_IDLE */
        gDp.bistActive = false;
        gDp.scanoutActive = false;
        gDp.stage = 4;
    }
    return true;
}

static void runBringupLocked() {
    const bool dpPlugged = (gDp.svid == 0xff01u && gDp.hpdState != 0u && gDp.muxCtrl != 0u);
    if (!dpPlugged) {
        if (gDp.stage > 0) {
            DpScanout::stop();
            if (gDp.mapped) {
                wr(kP0 + kRegTpgMainCtrl, 0u);
                wr(kP0 + kRegTimingEngineEn, 0u);
                wr(kP0 + kRegBistEnable, 0u);
                wr(kLink + kRegMainlinkCtrl, 0u);
            }
            DpPhy::powerOff();
            (void)Wcd939x::configure(gDp.orientation == 1u, false, true);
            gDp.stage = 0;
            gDp.lastErr = 0;
            gDp.edidValid = false;
            gDp.bistActive = false;
            gDp.scanoutActive = false;
            gDp.trainedRateMbps = 0;
            gDp.trainedLanes = 0;
            printf("TB710FU DP: disconnected\n");
        }
        return;
    }

    if (!gDp.mapped) {
        if (!mapMmio(gDp.dp, kDpBase, kDpBytes)) {
            gDp.stage = -1;
            gDp.lastErr = -12;
            return;
        }
        gDp.mapped = true;
    }

    const bool reverse = (gDp.orientation == 1u) ^ gDp.flipRevProbe;
    gDp.effectiveRev = reverse;
    /* Pin assignment C(3)/E(5) = 4 lanes DP-only; D(4)/F(6) = 2 lanes USB3+DP */
    const bool dpOnly4Lane = (gDp.muxCtrl == 2u) || (gDp.pinAssignment == 3u) || (gDp.pinAssignment == 5u);

    /* Mainline bring-up order (dp_display.c + dp_ctrl.c):
     * 1) Enable DISP_CC AHB + DPTX0 AUX core clocks so DP0 AHB/AUX registers are live.
     * 2) Route Type-C SBU1/SBU2 to DP AUX on WCD939x.
     * 3) Reset DP0 controller (SW_RESET) AND pulse DP_PHY_CTRL reset (0x05 -> 0x00)
     *    BEFORE programming QMP DP PHY; pulsing DP_PHY_CTRL after initAux() wipes
     *    DP_PHY_PD_CTL back to its powered-down reset default (0x78).
     * 4) Initialize QMP DP PHY (PD_CTL=0x67, BIAS=0x17, AUX_CFG0..9).
     * 5) Reset & enable AUX controller. */
    if (gDp.scanoutActive) {
        DpScanout::stop();
        gDp.scanoutActive = false;
    }
    if (!DpPhy::enableCoreClocks()) {
        gDp.stage = -2;
        gDp.lastErr = -19;
        return;
    }

    /* Route Type-C SBU1/SBU2 to DP AUXP/AUXM on the WCD939x USBSS switch (i2c@a8c000 @ 0x0e). */
    if (!Wcd939x::configure(reverse, true, !dpOnly4Lane)) {
        printf("TB710FU DP: WCD939x SBU switch failed rc=%d err=%x (continuing to probe AUX)\n",
               Wcd939x::gWcd.lastRc, Wcd939x::gWcd.lastErrStatus);
    }

    wr(kAhb + kRegSwReset, 1u);
    IODelay(1000);
    wr(kAhb + kRegSwReset, 0u);
    gDp.hwVersion = rd(kAhb + kRegHwVersion);
    wr(kAhb + kRegPhyCtrl, 0x05u); /* DP_PHY_CTRL_SW_RESET | DP_PHY_CTRL_SW_RESET_PLL */
    IODelay(1000);
    wr(kAhb + kRegPhyCtrl, 0x00u);

    if (!DpPhy::initAux(reverse, dpOnly4Lane)) {
        gDp.stage = -2;
        gDp.lastErr = -19;
        return;
    }
    auxResetAndEnable();
    gDp.stage = 1;

    if (auxDpcdRead(0x00000u, gDp.dpcd, 16u) < 0) {
        gDp.stage = -3;
        gDp.lastErr = -60;
        printf("TB710FU DP: DPCD read failed (hw=0x%08x)\n", gDp.hwVersion);
        return;
    }
    gDp.stage = 2;

    gDp.edidValid = readEdidBlock(0u, gDp.edid);
    gDp.edidExtValid = false;
    if (gDp.edidValid) {
        parseEdidName(gDp.edid, gDp.monitorName);
        if (gDp.edid[126] >= 1u) {
            gDp.edidExtValid = readEdidBlock(1u, gDp.edidExt);
        }
        gDp.stage = 3;
    } else {
        strlcpy(gDp.monitorName, "Fallback1080p", sizeof(gDp.monitorName));
    }

    uint32_t maxLanes = gDp.dpcd[2] & 0x1fu;
    if (maxLanes > (dpOnly4Lane ? 4u : 2u)) maxLanes = dpOnly4Lane ? 4u : 2u;
    if (maxLanes != 4u && maxLanes != 2u) maxLanes = 2u;
    const bool enhanced = (gDp.dpcd[2] & 0x80u) != 0u;
    const bool tps3 = (gDp.dpcd[2] & 0x40u) != 0u;
    uint32_t maxRate = (uint32_t)gDp.dpcd[1] * 270u;
    if (maxRate > 5400u) maxRate = 5400u; /* cap at HBR2 for stability */
    if (maxRate != 5400u && maxRate != 2700u && maxRate != 1620u) maxRate = 2700u;

    /* Try descending link rates: maxRate -> 2700 -> 1620 */
    const uint32_t rates[3] = {maxRate, 2700u, 1620u};
    bool trained = false;
    for (int r = 0; r < 3 && !trained; ++r) {
        if (rates[r] > maxRate) continue;
        if (r > 0 && rates[r] == rates[r - 1]) continue;
        trained = trainLink(rates[r], maxLanes, reverse, enhanced, tps3);
    }
    if (!trained) {
        if (gDp.edidValid) {
            gDp.mode = selectModeForLink(gDp.edid, gDp.edidExtValid, gDp.edidExt, maxLanes, maxRate);
        }
        gDp.stage = -4;
        printf("TB710FU DP: link training failed err=%d (dpcd=%02x.%02x.%02x st=%02x.%02x.%02x.%02x.%02x.%02x ml=%x)\n",
               gDp.lastErr, gDp.dpcd[0], gDp.dpcd[1], gDp.dpcd[2],
               gDp.lastTrainSt[0], gDp.lastTrainSt[1], gDp.lastTrainSt[2],
               gDp.lastTrainSt[3], gDp.lastTrainSt[4], gDp.lastTrainSt[5], gDp.lastMlReady);
        return;
    }

    /* Pick the best EDID/CEA mode (or forced override via kern.tb710fu_dp_mode) */
    (void)selectActiveMode(gDp.mode);

    gDp.stage = 4;
    gDp.lastErr = 0;
    printf("TB710FU DP: trained %ux%uMbps '%s' %ux%u@%uHz (edid=%d ext=%d)\n",
           gDp.trainedLanes, gDp.trainedRateMbps, gDp.monitorName,
           gDp.mode.hActive, gDp.mode.vActive, gDp.mode.refreshHz,
           gDp.edidValid ? 1 : 0, gDp.edidExtValid ? 1 : 0);

    if (gDp.bistWanted || gDp.scanoutWanted) {
        (void)configureVideoOutput(gDp.mode, gDp.bistWanted, gDp.scanoutWanted);
    }
}

static void dpWorker(void *, wait_result_t) {
    for (;;) {
        IOLockLock(gDp.lock);
        while (!gDp.workPending) {
            IOLockSleep(gDp.lock, &gDp.workPending, THREAD_UNINT);
        }
        gDp.workPending = false;
        const bool retrain = gDp.retrainReq;
        gDp.retrainReq = false;
        if (retrain && gDp.hpdIrq != 0u && gDp.stage == 5 &&
            gDp.svid == 0xff01u && gDp.hpdState != 0u && gDp.muxCtrl != 0u &&
            linkStillLockedLocked()) {
            /* Spurious/benign HPD_IRQ while sink still holds CR+EQ+ALIGN lock: keep stream live */
            gDp.hpdIrq = 0u;
        } else if (retrain || gDp.stage < 4 || gDp.hpdState == 0u) {
            runBringupLocked();
        } else if (gDp.stage >= 4) {
            ModeTiming desired = gDp.mode;
            (void)selectActiveMode(desired);
            const bool modeChanged = (desired.hActive != gDp.mode.hActive ||
                                      desired.vActive != gDp.mode.vActive ||
                                      desired.pclkKhz != gDp.mode.pclkKhz);
            if (modeChanged || gDp.bistWanted != gDp.bistActive ||
                (!gDp.bistWanted && gDp.scanoutWanted != gDp.scanoutActive)) {
                gDp.mode = desired;
                (void)configureVideoOutput(gDp.mode, gDp.bistWanted, gDp.scanoutWanted);
            }
        }
        IOLockUnlock(gDp.lock);
    }
}

static int dpStatusSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    char buf[768];
    uint32_t phyPd = 0u, phyOv = 0u, phyMd = 0u, phyTc = 0u, auxCbcr = 0u, linkDiv = 0u, clkAct = 0u;
    IOLockLock(gDp.lock);
    DpPhy::readAuxDbg(&phyPd, &phyOv, &phyMd, &phyTc, &auxCbcr, &linkDiv);
    if (gDp.mapped) clkAct = rd(kAhb + kRegClkActive);
    snprintf(buf, sizeof(buf),
             "stage=%d err=%d hw=0x%08x alt=(cnt=%u port=%u orient=%u mux=%u svid=0x%04x pin=%u hpd=%u irq=%u) "
             "wcd=(rc=%d err=%x aux=%d usb=%d regs=%02x/%02x/%02x/%02x) "
             "phy=(aux=%d pll=%d dp4=%d) auxdbg=(rc=%d int=%x st=%x py=%x pd=%x ov=%x md=%x tc=%x ac=%x ld=%x ca=%x rev=%d) "
             "dpcd=(%02x,%02x,%02x) tr=(r=%u st=%02x.%02x.%02x.%02x.%02x.%02x ml=%x i2=%x) "
             "edid=(ok=%d ext=%d name=%s mode=%ux%u@%u pclk=%ukHz) "
             "link=(%ux%uMbps sw=%u pre=%u) bist=%d scanout=(en=%d active=%d frames=%u flips=%u errs=%u fb=%ux%u pctl=%x g=%x)",
             gDp.stage, gDp.lastErr, gDp.hwVersion,
             gDp.altNotifyCount, gDp.port, gDp.orientation, gDp.muxCtrl, gDp.svid,
             gDp.pinAssignment, gDp.hpdState, gDp.hpdIrq,
             Wcd939x::gWcd.lastRc, Wcd939x::gWcd.lastErrStatus,
             Wcd939x::gWcd.auxEnabled ? 1 : 0, Wcd939x::gWcd.usbEnabled ? 1 : 0,
             Wcd939x::gWcd.dbgEn, Wcd939x::gWcd.dbgSel0, Wcd939x::gWcd.dbgFunc, Wcd939x::gWcd.dbgCntl,
             DpPhy::gPhy.auxReady ? 1 : 0, DpPhy::gPhy.pllReady ? 1 : 0, DpPhy::gPhy.dpOnly4Lane ? 1 : 0,
             gDp.lastAuxRc, gDp.lastAuxInt, gDp.lastAuxSt, gDp.lastPhyAuxSt,
             phyPd, phyOv, phyMd, phyTc, auxCbcr, linkDiv, clkAct, gDp.effectiveRev ? 1 : 0,
             gDp.dpcd[0], gDp.dpcd[1], gDp.dpcd[2],
             gDp.lastLinkRateTry, gDp.lastTrainSt[0], gDp.lastTrainSt[1], gDp.lastTrainSt[2],
             gDp.lastTrainSt[3], gDp.lastTrainSt[4], gDp.lastTrainSt[5], gDp.lastMlReady, gDp.lastIntr2,
             gDp.edidValid ? 1 : 0, gDp.edidExtValid ? 1 : 0,
             gDp.monitorName[0] ? gDp.monitorName : "none",
             gDp.mode.hActive, gDp.mode.vActive, gDp.mode.refreshHz, gDp.mode.pclkKhz,
             gDp.trainedLanes, gDp.trainedRateMbps, gDp.swingLvl, gDp.preLvl,
             gDp.bistActive ? 1 : 0,
             gDp.scanoutWanted ? 1 : 0, gDp.scanoutActive ? 1 : 0,
             DpScanout::frameCount(), DpScanout::gScanout.liveFlips, DpScanout::gScanout.dma2Errs,
             DpScanout::gScanout.fbW, DpScanout::gScanout.fbH,
             DpScanout::gScanout.panelCtlMask, DpScanout::gScanout.ownerGuardMask);
    IOLockUnlock(gDp.lock);
    return sysctl_handle_string(oid, buf, sizeof(buf), req);
}

static int dpScanoutSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    int val = gDp.scanoutWanted ? 1 : 0;
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    IOLockLock(gDp.lock);
    gDp.scanoutWanted = (val != 0);
    gDp.workPending = true;
    IOLockWakeup(gDp.lock, &gDp.workPending, false);
    IOLockUnlock(gDp.lock);
    return 0;
}

static int dpBistSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    int val = gDp.bistWanted ? 1 : 0;
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    IOLockLock(gDp.lock);
    gDp.bistWanted = (val != 0);
    gDp.workPending = true;
    IOLockWakeup(gDp.lock, &gDp.workPending, false);
    IOLockUnlock(gDp.lock);
    return 0;
}

static int dpRetrainSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    int val = 0;
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if (val != 0) {
        IOLockLock(gDp.lock);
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

static int dpModeSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    int val = gDp.forceMode;
    const int err = sysctl_handle_int(oid, &val, 0, req);
    if (err || !req->newptr) return err;
    if (val < 0 || val > 2) return 22;
    IOLockLock(gDp.lock);
    gDp.forceMode = val;
    gDp.hpdIrq = 0u;
    gDp.retrainReq = true; /* clean retrain guarantees 0 -> 0x80 edge and fresh sink timing lock */
    gDp.workPending = true;
    IOLockWakeup(gDp.lock, &gDp.workPending, false);
    IOLockUnlock(gDp.lock);
    return 0;
}

static int dpDiagSysctl(struct sysctl_oid *oid, void *, int, struct sysctl_req *req) {
    char buf[1024];
    uint8_t ds[4] = {}, rdInt = 0u, lcfg[9] = {}, post[8] = {}, pwr = 0u;
    uint32_t c[12] = {};
    IOLockLock(gDp.lock);
    DpPhy::readClockDbg(c);
    if (gDp.mapped) {
        (void)auxDpcdRead(0x00005u, ds, 4u);
        (void)auxDpcdRead(0x0000eu, &rdInt, 1u);
        (void)auxDpcdRead(0x00100u, lcfg, 9u);
        (void)auxDpcdRead(0x00200u, post, 8u);
        (void)auxDpcdRead(0x00600u, &pwr, 1u);
        snprintf(buf, sizeof(buf),
                 "fm=%d mode=(%u,%u,%u,%u %u,%u,%u,%u hn=%d vn=%d) "
                 "dpcd=(ds=%02x.%02x.%02x.%02x ri=%02x pwr=%02x lcfg=%02x.%02x.%02x/%02x.%02x "
                 "post=%02x.%02x.%02x.%02x.%02x.%02x.%02x.%02x) "
                 "lnk=(mc=%x sc=%x cc=%x m=%u n=%u tot=%x st=%x swp=%x act=%x misc=%x vb=%x vb2=%x lm=%x mr=%x tu=%x) "
                 "p0=(bist=%x te=%x ic=%x tpg=%x tcfg=%x dto=%x af=%x) "
                 "ahb=(cc=%x ca=%x i1=%x i2=%x) "
                 "cc=(p0=%x/%x m=%u n=%x d=%x cb=%x l=%x/%x div=%x lcb=%x icb=%x acb=%x)",
                 gDp.forceMode,
                 gDp.mode.hActive, gDp.mode.hBlank, gDp.mode.hFront, gDp.mode.hSync,
                 gDp.mode.vActive, gDp.mode.vBlank, gDp.mode.vFront, gDp.mode.vSync,
                 gDp.mode.hSyncNeg ? 1 : 0, gDp.mode.vSyncNeg ? 1 : 0,
                 ds[0], ds[1], ds[2], ds[3], rdInt, pwr,
                 lcfg[0], lcfg[1], lcfg[2], lcfg[7], lcfg[8],
                 post[0], post[1], post[2], post[3], post[4], post[5], post[6], post[7],
                 rd(kLink + kRegMainlinkCtrl), rd(kLink + kRegStateCtrl), rd(kLink + kRegConfigCtrl),
                 rd(kLink + kRegSwMvid), rd(kLink + kRegSwNvid),
                 rd(kLink + kRegTotalHorVer), rd(kLink + kRegStartHorVer),
                 rd(kLink + kRegSyncWidthPol), rd(kLink + kRegActiveHorVer),
                 rd(kLink + kRegMisc1Misc0), rd(kLink + kRegValidBoundary),
                 rd(kLink + kRegValidBoundary2), rd(kLink + kRegLaneMapping),
                 rd(kLink + kRegMainlinkReady), rd(kLink + kRegTu),
                 rd(kP0 + kRegBistEnable), rd(kP0 + kRegTimingEngineEn), rd(kP0 + kRegIntfConfig),
                 rd(kP0 + kRegTpgMainCtrl), rd(kP0 + kRegTpgVideoCfg),
                 rd(kP0 + kRegDscDto), rd(kP0 + kRegAsyncFifoCfg),
                 rd(kAhb + kRegClkCtrl), rd(kAhb + kRegClkActive),
                 rd(kAhb + kRegIntrStatus), rd(kAhb + kRegIntrStatus2),
                 c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11]);
    } else {
        snprintf(buf, sizeof(buf), "unmapped");
    }
    IOLockUnlock(gDp.lock);
    return sysctl_handle_string(oid, buf, sizeof(buf), req);
}

static void start() {
    if (gDp.started) return;
    gDp.lock = IOLockAlloc();
    if (!gDp.lock) return;
    strlcpy(gDp.monitorName, "none", sizeof(gDp.monitorName));
    gDp.scanoutWanted = true;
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

    gDpScanoutOid.oid_parent = &sysctl__kern_children;
    gDpScanoutOid.oid_number = OID_AUTO;
    gDpScanoutOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpScanoutOid.oid_name = "tb710fu_dp_scanout";
    gDpScanoutOid.oid_handler = dpScanoutSysctl;
    gDpScanoutOid.oid_fmt = "I";
    gDpScanoutOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpScanoutOid);

    gDpModeOid.oid_parent = &sysctl__kern_children;
    gDpModeOid.oid_number = OID_AUTO;
    gDpModeOid.oid_kind = int(CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_ANYBODY | CTLFLAG_KERN | CTLFLAG_LOCKED | CTLFLAG_OID2);
    gDpModeOid.oid_name = "tb710fu_dp_mode";
    gDpModeOid.oid_handler = dpModeSysctl;
    gDpModeOid.oid_fmt = "I";
    gDpModeOid.oid_version = SYSCTL_OID_VERSION;
    sysctl_register_oid(&gDpModeOid);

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
    printf("TB710FU DP: Alt-Mode controller ready (kern.tb710fu_dp_status)\n");
}

} // namespace DpCtrl
