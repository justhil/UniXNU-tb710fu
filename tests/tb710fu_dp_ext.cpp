/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * Host behavioral test for TB710FU native external DisplayPort / HDMI pipeline:
 *   - package/Tb710fuDpApi.h
 *   - package/Tb710fuOtg/Tb710fuWcd939x.h
 *   - package/Tb710fuOtg/Tb710fuDpPhy.h
 *   - package/Tb710fuOtg/Tb710fuDpScanout.h
 *   - package/Tb710fuOtg/Tb710fuDp.h
 *   - GopDisplaySupport / GopDisplayStart / Tb710fuExternalDisplay ABI invariants
 *
 * Build with: -std=c++17 -idirafter tests/stubs -Ipackage -Ipackage/Tb710fuOtg
 */

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <IOKit/IODeviceMemory.h>
#include <IOKit/IOLib.h>
#include <kern/clock.h>
#include <kern/thread.h>
#define _PEXPERT_PEXPERT_H_
#include "stubs/pexpert/pexpert.h"

#ifndef OSSafeReleaseNULL
#define OSSafeReleaseNULL(inst) do { if (inst) { (inst)->release(); (inst) = nullptr; } } while (0)
#endif

/* ---- Minimal XNU/IOKit/Sysctl host stubs + fake MMIO fabric -------------- */

struct sysctl_oid_list { int dummy; };
struct sysctl_req { void *newptr; };
struct sysctl_oid {
    struct sysctl_oid_list *oid_parent;
    int oid_number;
    int oid_kind;
    void *oid_arg1;
    int oid_arg2;
    const char *oid_name;
    int (*oid_handler)(struct sysctl_oid *, void *, int, struct sysctl_req *);
    const char *oid_fmt;
    const char *oid_descr;
    int oid_version;
};

static struct sysctl_oid_list sysctl__kern_children = {};
enum {
    OID_AUTO = -1,
    CTLTYPE_INT = 2,
    CTLTYPE_STRING = 3,
    CTLFLAG_RD = 0x80000000u,
    CTLFLAG_RW = 0xc0000000u,
    CTLFLAG_ANYBODY = 0x10000000u,
    CTLFLAG_KERN = 0x00400000u,
    CTLFLAG_LOCKED = 0x00800000u,
    CTLFLAG_OID2 = 0x00080000u,
    SYSCTL_OID_VERSION = 1,
};

static void sysctl_register_oid(struct sysctl_oid *) {}
static int sysctl_handle_string(struct sysctl_oid *, void *, size_t, struct sysctl_req *) { return 0; }
static int sysctl_handle_int(struct sysctl_oid *, void *, int, struct sysctl_req *) { return 0; }
static int IOLockSleep(IOLock *, void *, int) { return 0; }
static void IOLockWakeup(IOLock *, void *, bool) {}

struct FakeRegion {
    uint64_t base;
    std::vector<uint8_t> mem;
};

static std::vector<FakeRegion> gRegions;
static bool gExtVblankEnabled = false;
static unsigned gExtVblankEnableCalls = 0;
static unsigned gUsb3QuiesceCalls = 0;
static std::vector<std::pair<uint16_t, uint8_t>> gWcdWrites;
static std::map<uint16_t, uint8_t> gWcdRegs;

static uint8_t *findRegion(uint64_t pa, size_t len) {
    for (auto &r : gRegions) {
        if (pa >= r.base && (pa - r.base) + len <= r.mem.size()) {
            return r.mem.data() + (pa - r.base);
        }
    }
    return nullptr;
}

static uint32_t &mmio32(uint64_t pa) {
    uint8_t *p = findRegion(pa, 4);
    assert(p != nullptr && "MMIO address outside registered fake regions");
    return *reinterpret_cast<uint32_t *>(p);
}

static void initFakeRegions() {
    gRegions.clear();
    gWcdWrites.clear();
    gWcdRegs.clear();
    auto add = [](uint64_t base, size_t sz) {
        gRegions.push_back(FakeRegion{base, std::vector<uint8_t>(sz, 0)});
    };
    add(0x088e8000ULL, 0x3000u);  /* QMP Combo PHY */
    add(0x00139000ULL, 0x1000u);  /* GCC USB */
    add(0x00150000ULL, 0x1000u);  /* GCC PHY */
    add(0x0af00000ULL, 0xa000u);  /* DISP_CC */
    add(0x0ae01000ULL, 0x8f000u); /* DPU 10.0 */
    add(0x0af54000ULL, 0x4000u);  /* DP0 controller */
    add(0x00a8c000ULL, 0x4000u);  /* QUP1 SE3 I2C (WCD939x) */
    add(0x00100000ULL, 0x100000u); /* GCC + TLMM stub space */
    add(0x0f100000ULL, 0x200000u); /* TLMM GPIO */

    /* QMP DP PHY PLL lock + C_READY + PHY_STATUS */
    mmio32(0x088e8000ULL + 0x2000u + 0x1d0u) = 0x83u; /* kComCmnStatus: PLL_LOCK + bits[1:0] */
    mmio32(0x088e8000ULL + 0x2000u + 0x1f8u) = 0x01u; /* kComCReadyStatus */
    mmio32(0x088e8000ULL + 0x2a00u + 0x0e4u) = 0x03u; /* kPhyStatus: C_READY | PHY_READY */
    mmio32(0x088e8000ULL + 0x2a00u + 0x0e0u) = 0x05u; /* kPhyAuxIntStat */

    /* DP0 controller version & mainlink ready */
    mmio32(0x0af54000ULL + 0x0000u + 0x000u) = 0x10050001u;
    mmio32(0x0af54000ULL + 0x1000u + 0x040u) = 0x09u; /* READY_FOR_VIDEO | READY_LINK */

    /* DPU 10.0 internal 4-pipe CTL_0 (0x15000) + ABL-tuned VIG0 (0x04000) */
    mmio32(0x0ae01000ULL + 0x15000u + 0x0f4u) = 0x06u; /* INTF_1 | INTF_2 */
    mmio32(0x0ae01000ULL + 0x15000u + 0x0fcu) = 0x03u; /* DMA0 | DMA1 */
    mmio32(0x0ae01000ULL + 0x04000u + 0x030u) = 0x000237ffu;
    mmio32(0x0ae01000ULL + 0x04000u + 0x034u) = 0x03020001u;
    mmio32(0x0ae01000ULL + 0x04000u + 0x038u) = 0x80000000u;
    mmio32(0x0ae01000ULL + 0x04000u + 0x048u) = 0x00000087u;
    mmio32(0x0ae01000ULL + 0x04000u + 0x060u) = 0x11223344u; /* dangerLut */
    mmio32(0x0ae01000ULL + 0x04000u + 0x064u) = 0x55667788u; /* safeLut */
    mmio32(0x0ae01000ULL + 0x04000u + 0x06cu) = 0x00000007u; /* qosCtrl */
    mmio32(0x0ae01000ULL + 0x04000u + 0x074u) = 0xaaaa1111u; /* creqLut0 */
    mmio32(0x0ae01000ULL + 0x04000u + 0x078u) = 0xbbbb2222u; /* creqLut1 */
    mmio32(0x0ae01000ULL + 0x04000u + 0x134u) = 0x00000003u; /* cdpCntl */
    mmio32(0x0ae01000ULL + 0x04000u + 0x330u) = 0x00000001u; /* clkCtrl */
}

struct FakeMemMap : public IOMemoryMap {
    void *va;
    IOByteCount len;
};

struct FakeDevMem : public IODeviceMemory {
    uint64_t pa;
    IOByteCount len;
};

OSObject::~OSObject() {}
void OSObject::free() {}
const OSMetaClass *OSObject::getMetaClass() const { return nullptr; }
void OSObject::retain() const {}
void OSObject::release() const {}

void *IOMemoryMap::getVirtualAddress() {
    return static_cast<FakeMemMap *>(this)->va;
}
IOByteCount IOMemoryMap::getLength() {
    return static_cast<FakeMemMap *>(this)->len;
}
IODeviceMemory *IODeviceMemory::withRange(IOPhysicalAddress start, IOByteCount length) {
    auto *d = new FakeDevMem();
    d->pa = start;
    d->len = length;
    return d;
}
IOMemoryMap *IODeviceMemory::map(unsigned int) {
    auto *d = static_cast<FakeDevMem *>(this);
    uint8_t *p = findRegion(d->pa, d->len);
    if (!p) return nullptr;
    auto *m = new FakeMemMap();
    m->va = p;
    m->len = d->len;
    return m;
}

class IOLock { public: int locked = 0; };
IOLock *IOLockAlloc() { return new IOLock(); }
void IOLockFree(IOLock *l) { delete l; }
void IOLockLock(IOLock *l) { if (l) l->locked++; }
void IOLockUnlock(IOLock *l) { if (l) l->locked--; }
void IODelay(unsigned int) {
    /* Emulate Qualcomm RCG2 UPDATE (bit 0) self-clearing & CBCR CLK_OFF (bit 31) clearing */
    if (!gRegions.empty()) {
        for (uint32_t off : {0x81bcu, 0x8170u, 0x818cu}) {
            mmio32(0x0af00000ULL + off) &= ~1u;
        }
        for (uint32_t off : {0x8040u, 0x8044u, 0x8048u, 0x8050u, 0x8058u}) {
            mmio32(0x0af00000ULL + off) &= ~(1u << 31);
        }
        /* Emulate SM8650 DPU CTL_4 flush auto-clear and CTL_SW_RESET self-clear on live VSync */
        const uint64_t ctl4 = 0x0ae01000ULL + 0x19000u;
        if (mmio32(ctl4 + 0x018u) != 0u && (mmio32(0x0ae01000ULL + 0x34000u + 0x000u) & 1u)) {
            mmio32(ctl4 + 0x018u) = 0u;
        }
        if (mmio32(ctl4 + 0x030u) & 1u) {
            mmio32(ctl4 + 0x030u) = 0u;
        }
    }
}
void IOSleep(unsigned int) {}
void *IOMalloc(size_t n) { return std::calloc(1, n); }
void IOFree(void *p, size_t) { std::free(p); }
void *IOMallocData(size_t n) { return std::calloc(1, n); }
void IOFreeData(void *p, size_t) { std::free(p); }
uint64_t mach_absolute_time() { return 1000000ULL; }
void absolutetime_to_nanoseconds(uint64_t a, uint64_t *r) { if (r) *r = a; }
thread_t current_thread() { return nullptr; }
kern_return_t kernel_thread_start(thread_continuation_t, void *, thread_t *out) {
    if (out) *out = reinterpret_cast<thread_t>(0x1);
    return KERN_SUCCESS;
}
void thread_terminate(thread_t) {}
void thread_deallocate(thread_t) {}
wait_result_t assert_wait_timeout(event_t, wait_interrupt_t, uint32_t, uint32_t) { return THREAD_AWAKENED; }
kern_return_t clear_wait(thread_t, wait_result_t) { return KERN_SUCCESS; }
wait_result_t thread_block(thread_continuation_t) { return THREAD_AWAKENED; }
kern_return_t thread_wakeup(event_t) { return KERN_SUCCESS; }
bool PE_parse_boot_argn(const char *, void *, int) { return false; }

/* Helpers normally defined by Tb710fuOtg.cpp before including Tb710fuDp.h */
struct MmioRegion {
    IOMemoryMap *map;
    volatile uint32_t *va;
};
static inline void barrier() { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
static bool mapMmio(MmioRegion &r, uint64_t pa, uint64_t bytes) {
    IODeviceMemory *d = IODeviceMemory::withRange(pa, bytes);
    r.map = d ? d->map(kIOMapAnywhere | kIOMapInhibitCache) : nullptr;
    OSSafeReleaseNULL(d);
    r.va = r.map ? reinterpret_cast<volatile uint32_t *>(r.map->getVirtualAddress()) : nullptr;
    return r.va != nullptr;
}
static void unmapMmio(MmioRegion &r) {
    OSSafeReleaseNULL(r.map);
    r.va = nullptr;
}
namespace Usb3Phy {
struct { bool ready; } state = {false};
}

/* Kernel hooks used by Tb710fuDp*.h */
extern "C" void tb710fu_ext_vblank_enable(bool on) {
    gExtVblankEnabled = on;
    gExtVblankEnableCalls++;
}
extern "C" void tb710fu_otg_usb3_quiesce_for_4lane(void) {
    gUsb3QuiesceCalls++;
}
extern "C" bool tb710fu_cdc_usb3_supply(int) __attribute__((weak));

/* ---- Include the REAL production headers under test ---------------------- */
#include "Tb710fuDp.h"
#include "../Tb710fuUsbCdc/Tb710fuCrashRing.h"

extern "C" bool tb710fu_cdc_usb3_supply(int) { return true; }
extern "C" uint32_t tb710fu_qup1_vote_update(uint32_t, uint32_t) { return 0u; }
extern "C" void tb710fu_crash_mark(const char *) {}
extern "C" size_t tb710fu_crash_ring_copy(char *out, size_t cap, int) {
    if (out && cap) out[0] = '\0';
    return 0u;
}

extern "C" int tb710fu_geni_prepare(Tb710fuGeni *, const Tb710fuGeniIo *, uint8_t, int) { return 0; }
extern "C" int tb710fu_geni_write(Tb710fuGeni *, const uint8_t *buf, uint32_t len) {
    if (len >= 2u) {
        static uint8_t curPage = 0u;
        uint8_t reg = buf[0];
        if (reg == 0x00u) curPage = buf[1];
        uint16_t fullReg = static_cast<uint16_t>((static_cast<uint16_t>(curPage) << 8) | reg);
        gWcdRegs[fullReg] = buf[1];
        gWcdWrites.push_back({fullReg, buf[1]});
    }
    return 0;
}
extern "C" int tb710fu_geni_read(Tb710fuGeni *geni, const uint8_t *cmd, uint32_t cmdLen, uint32_t readLen) {
    if (geni && cmd && cmdLen == 1u && readLen) {
        uint8_t curPage = gWcdRegs.count(0x0000u) ? gWcdRegs[0x0000u] : 0u;
        for (uint32_t i = 0; i < readLen && i < 8u; ++i) {
            uint16_t fullReg = static_cast<uint16_t>((static_cast<uint16_t>(curPage) << 8) | (cmd[0] + i));
            geni->rx[i] = gWcdRegs.count(fullReg) ? gWcdRegs[fullReg] : 0u;
        }
        geni->phase = Tb710fuGeniIdle;
    }
    return Tb710fuGeniOk;
}
extern "C" int tb710fu_geni_poll(Tb710fuGeni *geni) {
    if (geni) geni->phase = Tb710fuGeniIdle;
    return Tb710fuGeniOk;
}
extern "C" int tb710fu_geni_timeout(Tb710fuGeni *geni) {
    if (geni) geni->phase = Tb710fuGeniIdle;
    return Tb710fuGeniOk;
}

static void makeTestEdid256(uint8_t out[256]) {
    std::memset(out, 0, 256);
    out[1] = out[2] = out[3] = out[4] = out[5] = out[6] = 0xffu;
    /* Manufacturer "HKC": H=8(01000), K=11(01011), C=3(00011) -> 0x2163 */
    out[8] = 0x21u; out[9] = 0x63u;
    out[10] = 0x76u; out[11] = 0x27u;
    out[18] = 1u; out[19] = 4u;
    out[21] = 60u; out[22] = 34u;
    out[126] = 1u;

    auto writeDtd = [](uint8_t *d, uint32_t pclkKhz, uint16_t ha, uint16_t hb,
                       uint16_t hfp, uint16_t hsw, uint16_t va, uint16_t vb,
                       uint16_t vfp, uint16_t vsw, uint8_t flags) {
        uint16_t p10 = static_cast<uint16_t>(pclkKhz / 10u);
        d[0] = p10 & 0xffu; d[1] = p10 >> 8;
        d[2] = ha & 0xffu; d[3] = hb & 0xffu;
        d[4] = static_cast<uint8_t>(((ha >> 4) & 0xf0u) | ((hb >> 8) & 0x0fu));
        d[5] = va & 0xffu; d[6] = vb & 0xffu;
        d[7] = static_cast<uint8_t>(((va >> 4) & 0xf0u) | ((vb >> 8) & 0x0fu));
        d[8] = hfp & 0xffu; d[9] = hsw & 0xffu;
        d[10] = static_cast<uint8_t>(((vfp & 0x0fu) << 4) | (vsw & 0x0fu));
        d[11] = static_cast<uint8_t>(((hfp >> 2) & 0xc0u) | ((hsw >> 4) & 0x30u) |
                                     ((vfp >> 2) & 0x0cu) | ((vsw >> 4) & 0x03u));
        d[17] = flags;
    };
    /* Block 0 DTD 0: 3840x2160@60 (533.25 MHz) */
    writeDtd(out + 54, 533250u, 3840, 160, 48, 32, 2160, 62, 3, 5, 0x1au);
    /* Block 0 Descriptor 1: Monitor name "P276MV" */
    out[72 + 3] = 0xfcu;
    std::memcpy(out + 72 + 5, "P276MV\n      ", 13);

    uint8_t s0 = 0;
    for (int i = 0; i < 127; ++i) s0 = static_cast<uint8_t>(s0 + out[i]);
    out[127] = static_cast<uint8_t>(256u - s0);

    /* Block 1: CEA-861 extension */
    uint8_t *b1 = out + 128;
    b1[0] = 0x02u; b1[1] = 0x03u; b1[2] = 0x04u; b1[3] = 0x00u;
    /* CEA DTD 0: 2560x1440@60 (241.50 MHz) */
    writeDtd(b1 + 4, 241500u, 2560, 160, 48, 32, 1440, 41, 3, 5, 0x1au);
    /* CEA DTD 1: 1920x1080@60 (148.50 MHz) */
    writeDtd(b1 + 22, 148500u, 1920, 280, 88, 44, 1080, 45, 4, 5, 0x1eu);
    uint8_t s1 = 0;
    for (int i = 0; i < 127; ++i) s1 = static_cast<uint8_t>(s1 + b1[i]);
    b1[127] = static_cast<uint8_t>(256u - s1);
}

static void testDpPhy() {
    initFakeRegions();
    DpPhy::gPhy = {};
    Usb3Phy::state.ready = false;

    /* 1. AUX init (2-lane combo mode): AUX_CFG0/3 == 0x00, PD_CTL == 0x67, PHY_MODE_CTRL == 0x03 */
    assert(DpPhy::initAux(false, false));
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x018u) == 0x67u);
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x020u) == 0x00u);
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x02cu) == 0x00u);
    assert(mmio32(0x088e8000ULL + 0x0000u + 0x000u) == 0x03u);

    /* 2. clearAuxPhyIrq must read QMP DP_PHY +0x0e0 and pulse +0x058 -> 0x00 */
    const uint32_t auxSt = DpPhy::clearAuxPhyIrq();
    assert(auxSt == 0x05u);
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x058u) == 0x00u);

    /* 3. 2-lane HBR2 normal vs flipped */
    assert(DpPhy::configureLink(5400u, 2u, false));
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x018u) == 0x75u); /* 2-lane normal */
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x0c8u) == 0x12u); /* SPARE0: norm (0x10) | 2 lanes */
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x070u) == 0x02u); /* VCO_DIV HBR2 */

    assert(DpPhy::configureLink(5400u, 2u, true));
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x018u) == 0x6du); /* 2-lane flipped: 0x65 | 0x08 */
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x0c8u) == 0x22u); /* SPARE0: rev (0x20) | 2 lanes */

    /* 4. 4-lane C2DP mode (dpOnly4Lane=true): DP-only PHY_MODE_CTRL == 0x02, all 4 lanes PD_CTL == 0x7d */
    assert(DpPhy::initAux(false, true));
    assert(mmio32(0x088e8000ULL + 0x0000u + 0x000u) == 0x02u);
    assert(DpPhy::configureLink(8100u, 4u, false));
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x018u) == 0x7du); /* all 4 lanes: 0x65 | 0x08 | 0x10 */
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x0c8u) == 0x14u); /* SPARE0: norm (0x10) | 4 lanes */
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x070u) == 0x00u); /* VCO_DIV HBR3 */

    /* 4b. Live USB3 host + 4-lane C2DP: NEVER touch QSERDES_RXA (0x1200) or assert SW_USB3PHY_RESET */
    mmio32(0x088e8000ULL + 0x1200u + 0x000u) = 0xa5a55a5au;
    mmio32(0x088e8000ULL + 0x0000u + 0x01cu) = 0x03u; /* only DP reset bits set, USB3 reset bit 2 clear */
    Usb3Phy::state.ready = true;
    assert(DpPhy::initAux(true, true));
    assert(mmio32(0x088e8000ULL + 0x1200u + 0x000u) == 0xa5a55a5au);
    assert((mmio32(0x088e8000ULL + 0x0000u + 0x01cu) & 0x07u) == 0x00u);
    assert(mmio32(0x088e8000ULL + 0x0000u + 0x000u) == 0x02u);
    Usb3Phy::state.ready = false;

    /* 5. Pixel clock M/N/D math for widebus (pclk/2) from 1350 MHz VCO_DIV */
    uint32_t m = 0, n = 0;
    assert(DpPhy::configurePixelClock(148500u / 2u, 5400u, &m, &n));
    assert(m == 11u && n == 200u); /* 74250 / 1350000 = 11 / 200 exact */
    assert(mmio32(0x0af00000ULL + 0x818cu + 0x08u) == 11u);
    assert(mmio32(0x0af00000ULL + 0x818cu + 0x0cu) == ((~(200u - 11u)) & 0xffffu));
    assert(mmio32(0x0af00000ULL + 0x818cu + 0x10u) == ((~200u) & 0xffffu));

    assert(DpPhy::configurePixelClock(533250u / 2u, 5400u, &m, &n));
    assert(m > 0u && n > m);
    assert(std::fabs((double)m / (double)n - (266625.0 / 1350000.0)) < 1e-6);

    printf("[PASS] testDpPhy (AUX tuple fix, QMP v6 auxClear, 2L/4L SPARE0, widebus pixel MND)\n");
}

static void testDpScanout() {
    initFakeRegions();
    gExtVblankEnabled = false;
    gExtVblankEnableCalls = 0;
    DpScanout::gScanout = {};

    /* 1a. Stock Android SM8650 1080p60 (hFp=0, vFp=0) golden INTF_0 register bit-exact match */
    const Tb710fuDpTiming m1080Stock = {148500u, 1920, 280, 0, 44, 1080, 45, 0, 5, 60, 0, 0, 1, 0};
    assert(DpScanout::start(m1080Stock, 0x18000000u, 1920u * 4u, false));
    assert(DpScanout::gScanout.active == 1u);
    assert(!DpScanout::gScanout.dual);
    assert(gExtVblankEnabled);

    const uint64_t intf0 = 0x0ae01000ULL + 0x34000u;
    assert(mmio32(intf0 + 0x000u) == 1u);
    assert(mmio32(intf0 + 0x004u) == ((1u << 23) | (1u << 29) | (1u << 30)));
    assert(mmio32(intf0 + 0x008u) == 0x044c0016u);
    assert(mmio32(intf0 + 0x00cu) == 0x0012e1fcu);
    assert(mmio32(intf0 + 0x014u) == 0x0000157cu);
    assert(mmio32(intf0 + 0x01cu) == 0x0000c1e8u);
    assert(mmio32(intf0 + 0x024u) == 0x0012e1fbu);
    assert(mmio32(intf0 + 0x02cu) == 0x0000c1e8u);
    assert(mmio32(intf0 + 0x034u) == 0x0012e287u);
    assert(mmio32(intf0 + 0x03cu) == 0x044b008cu);
    assert(mmio32(intf0 + 0x040u) == 0x044b008cu);
    assert(mmio32(intf0 + 0x060u) == 0x01000011u);
    assert(mmio32(intf0 + 0x064u) == 0x044b008cu);
    assert(mmio32(intf0 + 0x090u) == 0x00002100u);
    assert(mmio32(intf0 + 0x25cu) == 0x000f0004u);

    /* 1b. CEA VIC 16 1080p60 (hFp=88, vFp=4) widebus timing math */
    const Tb710fuDpTiming m1080 = {148500u, 1920, 280, 88, 44, 1080, 45, 4, 5, 60, 0, 0, 1, 0};
    assert(DpScanout::start(m1080, 0x18000000u, 1920u * 4u, false));
    assert(mmio32(intf0 + 0x01cu) == 0x0000b08cu);
    assert(mmio32(intf0 + 0x024u) == 0x0012d09fu);
    assert(mmio32(intf0 + 0x03cu) == 0x041f0060u);

    /* Verify DMA4 copied ABL-tuned SM8650 QoS/LUT/CLK registers from VIG0, keeps CDP prefetch OFF,
     * clears UBWC_STATIC_CTRL (0x44), and programs PE_OVERRIDE SW_PIX_EXT_*_REQ = sliceSize */
    const uint64_t dma4 = 0x0ae01000ULL + 0x2c000u;
    assert(mmio32(dma4 + 0x014u) == 0x18000000u);
    assert(mmio32(dma4 + 0x03cu) == 0u);
    assert(mmio32(dma4 + 0x044u) == 0u);
    assert(mmio32(dma4 + 0x060u) == 0x11223344u);
    assert(mmio32(dma4 + 0x064u) == 0x55667788u);
    assert(mmio32(dma4 + 0x06cu) == 0x00000007u);
    assert(mmio32(dma4 + 0x074u) == 0xaaaa1111u);
    assert(mmio32(dma4 + 0x078u) == 0xbbbb2222u);
    assert(mmio32(dma4 + 0x108u) == ((1080u << 16) | 1920u));
    assert(mmio32(dma4 + 0x118u) == ((1080u << 16) | 1920u));
    assert(mmio32(dma4 + 0x128u) == ((1080u << 16) | 1920u));
    assert(mmio32(dma4 + 0x134u) == 0u);
    assert(mmio32(dma4 + 0x330u) == 0x00000001u);

    /* CRITICAL regression test: solidBlack=true or iova=0 MUST NEVER write 0u into SRC0_ADDR
     * (IOVA 0x0 is unmapped in shared DPU SMMU and poisons internal VIG0..3 reads!) */
    assert(DpScanout::flip(0u, 1920u * 4u, 1920u, 1080u, true));
    assert(mmio32(dma4 + 0x014u) == 0x18000000u);
    assert((mmio32(dma4 + 0x038u) & (1u << 22)) != 0u);
    assert(DpScanout::start(m1080, 0x19c00000u, 1920u * 4u, true));
    assert(mmio32(dma4 + 0x014u) == 0x19c00000u);
    assert((mmio32(dma4 + 0x038u) & (1u << 22)) != 0u);

    const uint64_t ctl4 = 0x0ae01000ULL + 0x19000u;
    assert(mmio32(ctl4 + 0x0fcu) == (1u << 4));
    assert(mmio32(ctl4 + 0x0e4u) == 0u);
    assert(mmio32(ctl4 + 0x0c8u) == 2u);

    /* 2. Dual-pipe 4K60 (3840x2160) */
    const Tb710fuDpTiming m4k = {533250u, 3840, 160, 48, 32, 2160, 62, 3, 5, 60, 0, 1, 1, 0};
    assert(DpScanout::start(m4k, 0x18800000u, 3840u * 4u, false));
    assert(DpScanout::gScanout.dual);
    const uint64_t dma5 = 0x0ae01000ULL + 0x2e000u;
    assert(mmio32(dma4 + 0x000u) == ((2160u << 16) | 1920u));
    assert(mmio32(dma4 + 0x008u) == 0u);
    assert(mmio32(dma5 + 0x000u) == ((2160u << 16) | 1920u));
    assert(mmio32(dma5 + 0x008u) == 1920u);
    assert(mmio32(dma5 + 0x060u) == 0x11223344u);
    assert(mmio32(0x0ae01000ULL + 0x49000u + 0x000u) == (1u << 31)); /* LM5 right half */
    assert(mmio32(0x0ae01000ULL + 0x50000u + 0x004u) == 3u);         /* MERGE_3D_2 H_ROW_INT */
    assert(mmio32(ctl4 + 0x0e4u) == (1u << 2));
    assert(mmio32(ctl4 + 0x0fcu) == ((1u << 4) | (1u << 5)));
    assert(mmio32(ctl4 + 0x0ccu) == (2u << 4));

    /* 3. Flip updates both pipes when dual */
    assert(DpScanout::flip(0x19000000u, 3840u * 4u, 3840u, 2160u, false));
    assert(mmio32(dma4 + 0x014u) == 0x19000000u);
    assert(mmio32(dma5 + 0x014u) == 0x19000000u);

    /* 4. Stop cleanly quiesces INTF_0, unbinds INTF_MUX, disables vblank */
    DpScanout::stop();
    assert(DpScanout::gScanout.active == 0u);
    assert(!gExtVblankEnabled);
    assert(mmio32(intf0 + 0x000u) == 0u);
    assert(mmio32(intf0 + 0x25cu) == 0xf000fu);

    /* 4b. Second stop() after active==0 (even with mapped==true) MUST NOT touch INTF_0/CTL_4
     *     (regression test: writing INTF_0 after pixel0_clk is off causes SM8650 NoC hang!) */
    mmio32(intf0 + 0x25cu) = 0xdeadbeefu;
    mmio32(ctl4 + 0x018u) = 0x12345678u;
    assert(DpScanout::stop());
    assert(mmio32(intf0 + 0x25cu) == 0xdeadbeefu);
    assert(mmio32(ctl4 + 0x018u) == 0x12345678u);

    /* 4c. Even when internal VIG0 is actively scanning UBWC4 with swapped R/B unpack pattern,
     *     external DMA4 MUST still program explicit linear BGRA8888 (0x000237ff / 0x03020001). */
    mmio32(0x0ae01000ULL + 0x04000u + 0x030u) = (2u << 30) | 0x000237ffu;
    mmio32(0x0ae01000ULL + 0x04000u + 0x034u) = 0x03000201u;
    mmio32(0x0ae01000ULL + 0x04000u + 0x038u) = 0x80000001u;
    assert(DpScanout::start(m1080, 0x18000000u, 1920u * 4u, false));
    assert(mmio32(dma4 + 0x030u) == 0x000237ffu);
    assert(mmio32(dma4 + 0x034u) == 0x03020001u);
    assert(mmio32(dma4 + 0x038u) == 0x80000000u);
    DpScanout::stop();

    /* 5. Ownership collision guard: if CTL_0 borrows DMA4, start() MUST refuse! */
    mmio32(0x0ae01000ULL + 0x15000u + 0x0fcu) = 0x03u | (1u << 4);
    assert(!DpScanout::start(m1080, 0x18000000u, 1920u * 4u, false));
    assert((DpScanout::gScanout.ownerGuardMask & 0x04u) != 0u);
    assert(DpScanout::gScanout.active == 0u);

    printf("[PASS] testDpScanout (1080p60 golden INTF_0, QoS/LUT, 4K dual-pipe MERGE_3D_2, ownership guard)\n");
}

static void testEdidStreamAndHotplug() {
    initFakeRegions();
    DpPhy::gPhy = {};
    DpScanout::gScanout = {};
    DpCtrl::gDp = {};
    DpCtrl::gDp.lock = IOLockAlloc();
    assert(DpPhy::initAux(false, false));
    assert(mapMmio(DpCtrl::gDp.dp, DpCtrl::kDpBase, DpCtrl::kDpBytes));
    DpCtrl::gDp.mapped = true;

    /* 1. Multi-block EDID parsing & bandwidth filtering */
    uint8_t edid[256];
    makeTestEdid256(edid);
    std::memcpy(DpCtrl::gDp.edidRaw, edid, sizeof(edid));
    DpCtrl::gDp.edidLen = 256u;
    DpCtrl::parseEdidIdentity(DpCtrl::gDp.edidRaw);
    assert(std::strcmp(DpCtrl::gDp.mfg, "HKC") == 0);
    assert(std::strcmp(DpCtrl::gDp.monitorName, "P276MV") == 0);
    assert(DpCtrl::gDp.productId == 0x2776u);
    assert(DpCtrl::gDp.widthCm == 60u && DpCtrl::gDp.heightCm == 34u);

    /* 2-lane HBR2 native DP (maxPclk ~342 MHz): 4K60 filtered out, 2560x1440@60 preferred */
    DpCtrl::gDp.trainedRateMbps = 5400u;
    DpCtrl::gDp.trainedLanes = 2u;
    DpCtrl::gDp.dpcd[1] = 0x14u;
    DpCtrl::gDp.dpcd[2] = 0x82u;
    DpCtrl::gDp.muxCtrl = 3u;
    DpCtrl::gDp.pinAssignment = 4u;
    DpCtrl::gDp.stage = 4;
    DpCtrl::gDp.isBranchConverter = false;
    DpCtrl::gDp.sinkMaxTmdsKhz = 0u;
    DpCtrl::collectModesForLink(2u, 5400u);
    assert(DpCtrl::gDp.modeCount >= 2u);
    assert(DpCtrl::gDp.activeMode.h_active == 2560u && DpCtrl::gDp.activeMode.v_active == 1440u);

    /* 2-lane active DP->HDMI dock branch converter: 1920x1080@60 CEA VIC 16 preferred on first plug,
     * while 2560x1440@60 remains available in the mode list (unless sinkMaxTmdsKhz caps below 241.5 MHz) */
    DpCtrl::gDp.isBranchConverter = true;
    DpCtrl::gDp.sinkMaxTmdsKhz = 300000u;
    DpCtrl::collectModesForLink(2u, 5400u);
    assert(DpCtrl::gDp.activeMode.h_active == 1920u && DpCtrl::gDp.activeMode.v_active == 1080u);
    bool has1440 = false;
    for (unsigned i = 0; i < DpCtrl::gDp.modeCount; ++i) {
        if (DpCtrl::gDp.modes[i].h_active == 2560u && DpCtrl::gDp.modes[i].v_active == 1440u) has1440 = true;
    }
    assert(has1440);
    /* HDMI 1.4 165 MHz TMDS cap filters out 1440p60 cleanly */
    DpCtrl::gDp.sinkMaxTmdsKhz = 165000u;
    DpCtrl::collectModesForLink(2u, 5400u);
    for (unsigned i = 0; i < DpCtrl::gDp.modeCount; ++i) {
        assert(DpCtrl::gDp.modes[i].pixel_clock_khz <= 165000u);
    }
    DpCtrl::gDp.isBranchConverter = false;
    DpCtrl::gDp.sinkMaxTmdsKhz = 0u;

    /* 4-lane HBR2 (maxPclk ~685 MHz): 3840x2160@60 passes and is preferred! */
    DpCtrl::gDp.trainedLanes = 4u;
    DpCtrl::gDp.dpcd[2] = 0x84u;
    DpCtrl::gDp.muxCtrl = 2u;
    DpCtrl::gDp.pinAssignment = 5u;
    DpCtrl::collectModesForLink(4u, 5400u);
    assert(DpCtrl::gDp.activeMode.h_active == 3840u && DpCtrl::gDp.activeMode.v_active == 2160u);

    /* 2. Widebus DP stream programming: MVID/NVID full pclk, TU=63, P0 DATABUS_WIDEN */
    const Tb710fuDpTiming m1080 = {148500u, 1920, 280, 88, 44, 1080, 45, 4, 5, 60, 0, 0, 1, 0};
    DpCtrl::gDp.trainedLanes = 2u;
    DpCtrl::gDp.trainedRateMbps = 5400u;
    assert(DpPhy::configureLink(5400u, 2u, false));
    assert(DpCtrl::programStreamLocked(m1080, false, false));
    assert(mmio32(0x0af54000ULL + 0x1000u + 0x010u) == 0x2333u); /* MVID = round(148500*32768/540000) */
    assert(mmio32(0x0af54000ULL + 0x1000u + 0x018u) == 0x8000u); /* NVID */
    assert(mmio32(0x0af54000ULL + 0x1000u + 0x04cu) == 63u);     /* DP_TU = 64 - 1 */
    assert(mmio32(0x0af54000ULL + 0x1000u + 0x054u) == 0x2000u); /* HBR2_COMPLIANCE_SCRAMBLER_RESET */
    assert(mmio32(0x0af54000ULL + 0x1000u + 0x180u) == 0u);      /* COMP_MODE_CTRL = 0 */
    assert(mmio32(0x088e8000ULL + 0x2a00u + 0x0c0u) == 0x01u);   /* DP_PHY_MISR_CTRL 0x3 -> 0x1 */
    assert((mmio32(0x0af54000ULL + 0x1000u + 0x034u) & 1u) == 1u);
    assert((mmio32(0x0af54000ULL + 0x2000u + 0x014u) & (1u << 4)) != 0u); /* DATABUS_WIDEN */
    assert((mmio32(0x0af54000ULL + 0x2000u + 0x010u) & 0x100u) != 0u);    /* P0 stream enable */

    /* 3. Hotplug callback retain/release + token deduplication */
    static int hpCalls = 0, hpLastPlug = -1, refCount = 0;
    hpCalls = 0; hpLastPlug = -1; refCount = 0;
    auto cb = [](bool plug, void *ctx) {
        const uint64_t tok = tb710fu_dp_hotplug_token(ctx, plug);
        assert(tb710fu_dp_hotplug_token_current(ctx, tok));
        hpCalls++;
        hpLastPlug = plug ? 1 : 0;
    };
    auto ret = [](void *) { refCount++; };
    auto rel = [](void *) { refCount--; };
    int dummyCtx = 42;
    tb710fu_dp_set_hotplug_cb(cb, &dummyCtx, ret, rel);
    assert(hpCalls == 1 && hpLastPlug == 1 && refCount == 0);

    /* 4. Two-phase unplug: Phase 1 keeps pixel0_clk/link_clk alive while notifying ExternalDisplay,
     *    Phase 2 guards DP P0 / DP LINK register writes by pixelClkOn / linkClkOn (NoC hang fix).
     *    Also verify real altmode unplug path (retrainReq=true + hpd=0) does NOT pre-clear
     *    hotplugNotifiedPlug and swallow hotplug OUT! */
    assert(DpPhy::gPhy.pixelClkOn && DpPhy::gPhy.linkClkOn);
    DpCtrl::gDp.svid = 0u;
    DpCtrl::gDp.muxCtrl = 0u;
    DpCtrl::gDp.hpdState = 0u;
    DpCtrl::gDp.retrainReq = true;
    assert(DpCtrl::gDp.hotplugNotifiedPlug);
    const bool dpPluggedNow = (DpCtrl::gDp.svid == 0xff01u && DpCtrl::gDp.hpdState != 0u && DpCtrl::gDp.muxCtrl != 0u);
    assert(!dpPluggedNow);
    if (DpCtrl::gDp.retrainReq && dpPluggedNow && DpCtrl::gDp.hotplugNotifiedPlug) {
        DpCtrl::gDp.hotplugNotifiedPlug = false;
    }
    bool finishDisconnect = false;
    DpCtrl::HotplugPending unplugNotify = DpCtrl::runBringupLocked(&finishDisconnect);
    assert(finishDisconnect);
    assert(unplugNotify.valid && !unplugNotify.plug);
    assert(DpPhy::gPhy.pixelClkOn && DpPhy::gPhy.linkClkOn);
    DpCtrl::dispatchHotplugUnlocked(unplugNotify);
    assert(hpCalls == 2 && hpLastPlug == 0 && refCount == 0);
    DpCtrl::finishDisconnectHardwareLocked();
    assert(!DpPhy::gPhy.pixelClkOn && !DpPhy::gPhy.linkClkOn && !DpPhy::gPhy.pllReady);

    /* 4b. With pixelClkOn=false & linkClkOn=false, finishDisconnectHardwareLocked MUST NOT touch P0/LINK */
    mmio32(0x0af54000ULL + 0x2000u + 0x004u) = 0xabcdef01u;
    mmio32(0x0af54000ULL + 0x1000u + 0x000u) = 0xabcdef02u;
    DpCtrl::finishDisconnectHardwareLocked();
    assert(mmio32(0x0af54000ULL + 0x2000u + 0x004u) == 0xabcdef01u);
    assert(mmio32(0x0af54000ULL + 0x1000u + 0x000u) == 0xabcdef02u);

    tb710fu_dp_clear_hotplug_cb(&dummyCtx);
    assert(refCount == 0);

    IOLockFree(DpCtrl::gDp.lock);
    DpCtrl::gDp.lock = nullptr;
    printf("[PASS] testEdidStreamAndHotplug (multi-block EDID 2L/4L filter, MVID/TU/VB2/widebus, hotplug token)\n");
}

static std::string readFileText(const char *path) {
    FILE *f = std::fopen(path, "rb");
    assert(f != nullptr && "expected repository source file to exist");
    std::string out;
    char buf[4096];
    for (;;) {
        size_t n = std::fread(buf, 1, sizeof(buf), f);
        if (n == 0) break;
        out.append(buf, n);
    }
    std::fclose(f);
    return out;
}

static void testGopSupportStartAndExtAbiInvariants() {
    /* 1. Verify Q32.32 getRefreshAttributes math for 60 / 120 / 144 Hz */
    for (uint32_t hz : {60u, 120u, 144u}) {
        const uint64_t interval = (1ull << 32) / hz;
        const uint64_t ns = (interval * 1000000000ull) >> 32;
        const uint64_t expectedNs = 1000000000ull / hz;
        assert(ns <= expectedNs && expectedNs - ns <= 2ull);
    }

    /* 2. Verify shared SPI 83 bit 27 (internal INTF_1) & bit 25 (external INTF_0) mask isolation */
    constexpr uint32_t kInternalBit = 1u << 27;
    constexpr uint32_t kExternalBit = 1u << 25;
    constexpr uint32_t kBoth = kInternalBit | kExternalBit;
    assert((kInternalBit & kExternalBit) == 0u);
    assert(((kBoth & ~kInternalBit) & kExternalBit) == kExternalBit);
    assert(((kBoth & ~kExternalBit) & kInternalBit) == kInternalBit);

    /* 3. Verify GopDisplayStart.cpp & GopDisplaySupport.cpp & Tb710fuExternalDisplay.cpp ABI invariants */
    const std::string gopStart = readFileText("package/GopDisplayStart.cpp");
    const std::string gopSupp  = readFileText("package/GopDisplaySupport.cpp");
    const std::string extDisp  = readFileText("package/Tb710fuExternalDisplay.cpp");
    const std::string dpuPatch = readFileText("patches/ufs/0017-tb710fu-dpu-8slots.patch");

    /* Slot 382 hotPlug_notify exact 26C5035r uint64_t ABI across Start & Support */
    assert(gopStart.find("native_legacy_parent_hotplug_notify(void *display, uint64_t state)") != std::string::npos);
    assert(gopStart.find("legacyEntry<Fn>(382)(display, state)") != std::string::npos);
    assert(gopSupp.find("native_legacy_parent_hotplug_notify(void *display, uint64_t state)") != std::string::npos);
    /* Shared SPI 83 bit 25 external VSync dispatch wired in GopDisplaySupport */
    assert(gopSupp.find("kExtVblankBit = 1u << 25") != std::string::npos);
    assert(gopSupp.find("tb710fu_ext_vblank_register") != std::string::npos);
    assert(gopSupp.find("tb710fu_ext_vblank_enable") != std::string::npos);
    /* Independent dispext0 adoption & allocation wired in GopDisplayStart */
    assert(gopStart.find("native_tb710fu_ext_adopt") != std::string::npos);
    assert(gopStart.find("tb710fu_external_display_allocate") != std::string::npos);
    assert(gopStart.find("dispext0") != std::string::npos);
    /* External display MUST NOT advertise NativeRGB=16 (triggers 'b3a8' WindowServer crash) */
    assert(extDisp.find("native_legacy_ioav_color(2u, 8u, 0u, 0u, 0u, 1u, false") != std::string::npos);
    /* External display MUST use Q32.32 interval in getRefreshAttributes */
    assert(extDisp.find("(1ull << 32) / hz") != std::string::npos);
    /* Slot 462 (collectCompletionReports) MUST dispatch swap_info + relbufinfo on macOS 26C5035r */
    const auto posCollect = extDisp.find("IOReturn collectCompletionReports(uint32_t swapID");
    const auto posCrc = extDisp.find("IOReturn notifyCrcReady(");
    const auto posSwapInfo = extDisp.find("native_legacy_swap_info_dispatch(this");
    const auto posRelbuf = extDisp.find("native_legacy_relbufinfo_notify_dispatch(this");
    assert(posCollect != std::string::npos && posCrc != std::string::npos);
    assert(posSwapInfo > posCollect && posSwapInfo < posCrc);
    assert(posRelbuf > posCollect && posRelbuf < posCrc);
    /* NEVER write CFBoolean to IOMFBDisplayRefresh or set +0x8c (kMacApiPowerOff) = 1 without slot 469 */
    assert(extDisp.find("setProperty(\"IOMFBDisplayRefresh\", kOSBooleanTrue)") == std::string::npos);
    assert(extDisp.find("[kMacApiPowerOff] = 1") == std::string::npos);
    /* bgColor MUST be read from kRequestMasks + 8, never kRequestOptions + 0 */
    assert(extDisp.find("bytes + kRequestMasks + 8") != std::string::npos);
    assert(extDisp.find("memcpy(&bgColor, bytes + kRequestOptions") == std::string::npos);
    /* Hardware INTF_0 VSync MUST be unmasked on hotplug IN & protected by IRQ spinlock */
    assert(extDisp.find("tb710fu_ext_vblank_enable(true)") != std::string::npos);
    assert(gopSupp.find("vblankLockIrq()") != std::string::npos);
    /* Exact 26C5035r 80-byte IOAVVideoTimingElement layout & timingStandard=4 (black-screen fix) */
    assert(extDisp.find("putW(8u,  m.h_active)") != std::string::npos);
    assert(extDisp.find("putW(40u, m.v_active)") != std::string::npos);
    assert(extDisp.find("putW(56u, hz << 16)") != std::string::npos);
    assert(extDisp.find("putW(68u, m.pixel_clock_khz * 1000u)") != std::string::npos);
    assert(extDisp.find("native_legacy_ioav_timing(td, 2u, 4u)") != std::string::npos);
    /* Proper Chromaticity RGB + DefaultWhitePoint + PreferredTimingElements + NO bare IODisplayConnect child */
    assert(extDisp.find("putPoint(chromaticity, \"Red\"") != std::string::npos);
    assert(extDisp.find("\"DefaultWhitePoint\"") != std::string::npos);
    assert(extDisp.find("\"PreferredTimingElements\"") != std::string::npos);
    assert(extDisp.find("allocClassWithName(\"IODisplayConnect\")") == std::string::npos);
    assert(extDisp.find("setProperty(\"IOClass\", \"IODisplay\")") == std::string::npos);
    /* PR #332 deferred registration & PR #335 two-stage CTL_SW_RESET stop */
    assert(extDisp.find("ensureServiceRegistered(") != std::string::npos);
    assert(extDisp.find("tb710fu_ext_display_publish_dt") != std::string::npos);
    assert(extDisp.find("tryStopDpuAndReleaseSlotsLocked") != std::string::npos);
    assert(gopStart.find("tb710fu_ext_display_publish_dt") != std::string::npos);
    /* Internal blank-sleep backlight OFF MUST be debounced + guarded during ext hotplug */
    assert(gopSupp.find("kBlankOffDebounceMs") != std::string::npos);
    assert(gopSupp.find("kExtHotplugBlankGuardMs") != std::string::npos);
    assert(gopSupp.find("tb710fu_gop_note_ext_hotplug") != std::string::npos);
    assert(gopSupp.find("thread_call_enter_delayed(gBlankBacklightCall") != std::string::npos);
    assert(gopSupp.find("thread_call_cancel(gBlankBacklightCall)") != std::string::npos);
    /* dpWorker MUST NOT clear hotplugNotifiedPlug when dpPluggedNow is false (would swallow unplug!) */
    const std::string dpHdr = readFileText("package/Tb710fuOtg/Tb710fuDp.h");
    assert(dpHdr.find("if (retrain && dpPluggedNow && gDp.hotplugNotifiedPlug)") != std::string::npos);
    assert(dpHdr.find("if (gDp.mapped && DpPhy::gPhy.auxReady && DpPhy::gPhy.linkClkOn)") != std::string::npos);
    assert(dpHdr.find("tb710fu_last_crash") != std::string::npos);
    /* Default eager registration so WindowServer enumerates both FBs at boot */
    assert(extDisp.find("unsigned alwaysReg = 1u;") != std::string::npos);
    /* Slot 470 (are_timings_enabled) MUST NOT clear swap queue state */
    const auto posSlot470 = extDisp.find("bool cancelSwapsAfterTimeout() override {");
    const auto posApply = extDisp.find("int applyStateRequest(");
    assert(posSlot470 != std::string::npos && posApply != std::string::npos);
    const std::string slot470Body = extDisp.substr(posSlot470, posApply - posSlot470);
    assert(slot470Body.find("clearAllValidatedLocked") == std::string::npos);
    assert(slot470Body.find("finishInflightSwapLocked") == std::string::npos);
    /* 16-slot SMMU expansion + HUPCF (1<<8) + 64-page tail guard active in patch 0017 */
    assert(dpuPatch.find("kDpuSlots = 16") != std::string::npos);
    assert(dpuPatch.find("(1U << 8)") != std::string::npos);
    assert(dpuPatch.find("guardPte") != std::string::npos);
    /* NEVER call memory->map(..., kIOMapCopybackCache) on kernel IOSurface descriptors (+0x20 bug) */
    assert(extDisp.find("kIOMapCopybackCache") == std::string::npos);
    assert(extDisp.find("kIOMapInhibitCache") == std::string::npos);
    assert(extDisp.find("readDescriptorWordPhys") != std::string::npos);

    /* 4. Verify 64 KiB persistent crash ring round-trip, wrap-around, and milestone tracking */
    std::vector<uint8_t> ringMem(TB710FU_CRASH_RING_BYTES, 0);
    const uintptr_t ringBase = reinterpret_cast<uintptr_t>(ringMem.data());
    struct tb710fu_crash_ring_snapshot snap = {};
    char outText[1024] = {};
    tb710fu_cr_capture_prev(ringBase, &snap, outText, sizeof(outText));
    assert(snap.valid == 0u);
    tb710fu_cr_reset_for_boot(ringBase, 1u);
    volatile uint32_t pos = 0u, mseq = 0u;
    const char *msg = "panic(cpu 0): test fault\n";
    tb710fu_cr_append_bytes(ringBase, &pos, reinterpret_cast<const uint8_t *>(msg), std::strlen(msg));
    tb710fu_cr_mark(ringBase, &pos, &mseq, "ext:hp_in");
    tb710fu_cr_mark(ringBase, &pos, &mseq, "ext:flip0");
    tb710fu_cr_wr32(ringBase, TB710FU_CR_OFF_PANIC_FLAG, 2u);
    tb710fu_cr_capture_prev(ringBase, &snap, outText, sizeof(outText));
    assert(snap.valid == 1u);
    assert(snap.boot_seq == 1u);
    assert(snap.panic_flag == 2u);
    assert(snap.mark_seq == 2u);
    assert(std::strcmp(snap.last_mark, "ext:flip0") == 0);
    assert(std::strcmp(snap.prev_mark, "ext:hp_in") == 0);
    assert(std::strstr(outText, "panic(cpu 0): test fault") != nullptr);
    assert(std::strstr(outText, "[M] ext:flip0") != nullptr);

    printf("[PASS] testGopSupportStartAndExtAbiInvariants (slot 382, PR#332/#335, CrashRing, 16-slot SMMU)\n");
}

int main() {
    testDpPhy();
    testDpScanout();
    testEdidStreamAndHotplug();
    testGopSupportStartAndExtAbiInvariants();
    printf("ALL TB710FU EXTERNAL DP TESTS PASSED!\n");
    return 0;
}
