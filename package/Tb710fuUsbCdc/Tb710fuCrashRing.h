/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * TB710FU 64 KiB warm-reboot persistent crash & milestone ring in stock
 * SM8650 ramoops_region tail (0x0AC3E0000..0x0AC3EFFFF, inside 0x0AC300000..0x0AC3FFFFF).
 *
 * Uses strictly 32-bit aligned header accesses and 8-bit byte accesses on
 * Device-nGnRnE (ml_io_map) memory so every write reaches LPDDR immediately
 * with zero alignment faults and zero cache-flush dependency even on sudden
 * NoC / watchdog / panic resets.
 */
#ifndef TB710FU_CRASH_RING_H
#define TB710FU_CRASH_RING_H

#include <stddef.h>
#include <stdint.h>

#define TB710FU_CRASH_RING_PA       0x0AC3E0000ULL
#define TB710FU_CRASH_RING_BYTES    0x10000u       /* 64 KiB */
#define TB710FU_CRASH_RING_MAGIC    0x54424352u    /* "TBCR" */
#define TB710FU_CRASH_RING_VERSION  1u
#define TB710FU_CRASH_HDR_BYTES     0x1000u        /* 4 KiB header */
#define TB710FU_CRASH_TEXT_CAP      (TB710FU_CRASH_RING_BYTES - TB710FU_CRASH_HDR_BYTES) /* 60 KiB */
#define TB710FU_CRASH_MARK_LEN      64u

/* Header word offsets (4-byte aligned, inside [0..0x1000)) */
#define TB710FU_CR_OFF_MAGIC        0x00u
#define TB710FU_CR_OFF_VERSION      0x04u
#define TB710FU_CR_OFF_BOOT_SEQ     0x08u
#define TB710FU_CR_OFF_WRITE_POS    0x0cu
#define TB710FU_CR_OFF_PANIC_FLAG   0x10u
#define TB710FU_CR_OFF_MARK_SEQ     0x14u
#define TB710FU_CR_OFF_LAST_MARK    0x20u /* 64 bytes */
#define TB710FU_CR_OFF_PREV_MARK    0x60u /* 64 bytes */

static inline void tb710fu_cr_dsb(void)
{
#if defined(__aarch64__) || defined(__arm64__)
    __asm__ volatile("dsb sy" ::: "memory");
#else
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
}

static inline uint32_t tb710fu_cr_rd32(uintptr_t base, uint32_t off)
{
    return *(volatile uint32_t *)(base + off);
}

static inline void tb710fu_cr_wr32(uintptr_t base, uint32_t off, uint32_t val)
{
    *(volatile uint32_t *)(base + off) = val;
}

static inline void tb710fu_cr_write_str(uintptr_t base, uint32_t off,
                                        const char *src, size_t maxLen)
{
    volatile uint8_t *dst = (volatile uint8_t *)(base + off);
    size_t i = 0;
    if (src && maxLen > 0) {
        for (; i + 1u < maxLen && src[i] != '\0'; ++i) {
            dst[i] = (uint8_t)src[i];
        }
    }
    for (; i < maxLen; ++i) {
        dst[i] = 0u;
    }
}

static inline void tb710fu_cr_read_str(uintptr_t base, uint32_t off,
                                       char *dst, size_t maxLen)
{
    const volatile uint8_t *src = (const volatile uint8_t *)(base + off);
    if (!dst || maxLen == 0) return;
    size_t i = 0;
    for (; i + 1u < maxLen; ++i) {
        uint8_t ch = src[i];
        if (ch == 0u) break;
        dst[i] = (ch >= 0x20u && ch <= 0x7eu) ? (char)ch : '?';
    }
    dst[i] = '\0';
}

struct tb710fu_crash_ring_snapshot {
    uint32_t valid;
    uint32_t boot_seq;
    uint32_t write_pos;
    uint32_t panic_flag;
    uint32_t mark_seq;
    char last_mark[TB710FU_CRASH_MARK_LEN];
    char prev_mark[TB710FU_CRASH_MARK_LEN];
    uint32_t text_len;
};

static inline void tb710fu_cr_capture_prev(uintptr_t base,
                                           struct tb710fu_crash_ring_snapshot *snap,
                                           char *textOut, size_t textCap)
{
    if (!snap) return;
    snap->valid = 0u;
    snap->boot_seq = 0u;
    snap->write_pos = 0u;
    snap->panic_flag = 0u;
    snap->mark_seq = 0u;
    snap->last_mark[0] = '\0';
    snap->prev_mark[0] = '\0';
    snap->text_len = 0u;
    if (!base) return;

    const uint32_t magic = tb710fu_cr_rd32(base, TB710FU_CR_OFF_MAGIC);
    const uint32_t ver   = tb710fu_cr_rd32(base, TB710FU_CR_OFF_VERSION);
    if (magic != TB710FU_CRASH_RING_MAGIC || ver != TB710FU_CRASH_RING_VERSION) {
        return;
    }

    snap->valid      = 1u;
    snap->boot_seq   = tb710fu_cr_rd32(base, TB710FU_CR_OFF_BOOT_SEQ);
    snap->write_pos  = tb710fu_cr_rd32(base, TB710FU_CR_OFF_WRITE_POS);
    snap->panic_flag = tb710fu_cr_rd32(base, TB710FU_CR_OFF_PANIC_FLAG);
    snap->mark_seq   = tb710fu_cr_rd32(base, TB710FU_CR_OFF_MARK_SEQ);
    tb710fu_cr_read_str(base, TB710FU_CR_OFF_LAST_MARK, snap->last_mark, sizeof(snap->last_mark));
    tb710fu_cr_read_str(base, TB710FU_CR_OFF_PREV_MARK, snap->prev_mark, sizeof(snap->prev_mark));

    if (!textOut || textCap < 2u || snap->write_pos == 0u) return;
    const uint32_t avail = (snap->write_pos < TB710FU_CRASH_TEXT_CAP)
        ? snap->write_pos : TB710FU_CRASH_TEXT_CAP;
    const uint32_t want = (avail < (uint32_t)(textCap - 1u)) ? avail : (uint32_t)(textCap - 1u);
    const uint32_t start = snap->write_pos - want;
    const volatile uint8_t *ring = (const volatile uint8_t *)(base + TB710FU_CRASH_HDR_BYTES);
    for (uint32_t i = 0; i < want; ++i) {
        const uint8_t b = ring[(start + i) % TB710FU_CRASH_TEXT_CAP];
        textOut[i] = (b == '\n' || b == '\t' || (b >= 0x20u && b <= 0x7eu)) ? (char)b : '.';
    }
    textOut[want] = '\0';
    snap->text_len = want;
}

static inline void tb710fu_cr_reset_for_boot(uintptr_t base, uint32_t nextBootSeq)
{
    if (!base) return;
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_MAGIC, TB710FU_CRASH_RING_MAGIC);
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_VERSION, TB710FU_CRASH_RING_VERSION);
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_BOOT_SEQ, nextBootSeq);
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_WRITE_POS, 0u);
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_PANIC_FLAG, 0u);
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_MARK_SEQ, 0u);
    tb710fu_cr_write_str(base, TB710FU_CR_OFF_LAST_MARK, "boot", TB710FU_CRASH_MARK_LEN);
    tb710fu_cr_write_str(base, TB710FU_CR_OFF_PREV_MARK, "", TB710FU_CRASH_MARK_LEN);
    tb710fu_cr_dsb();
}

static inline void tb710fu_cr_append_bytes(uintptr_t base, volatile uint32_t *posState,
                                           const uint8_t *bytes, size_t len)
{
    if (!base || !posState || !bytes || len == 0u) return;
    volatile uint8_t *ring = (volatile uint8_t *)(base + TB710FU_CRASH_HDR_BYTES);
    uint32_t pos = __atomic_fetch_add(posState, (uint32_t)len, __ATOMIC_RELAXED);
    for (size_t i = 0; i < len; ++i) {
        const uint8_t b = bytes[i];
        ring[(pos + (uint32_t)i) % TB710FU_CRASH_TEXT_CAP] = (b == '\r') ? (uint8_t)' ' : b;
    }
    const uint32_t end = pos + (uint32_t)len;
    if (end > tb710fu_cr_rd32(base, TB710FU_CR_OFF_WRITE_POS)) {
        tb710fu_cr_wr32(base, TB710FU_CR_OFF_WRITE_POS, end);
    }
}

static inline void tb710fu_cr_mark(uintptr_t base, volatile uint32_t *posState,
                                   volatile uint32_t *markSeqState, const char *tag)
{
    if (!base || !tag || !tag[0]) return;
    char prev[TB710FU_CRASH_MARK_LEN];
    tb710fu_cr_read_str(base, TB710FU_CR_OFF_LAST_MARK, prev, sizeof(prev));
    tb710fu_cr_write_str(base, TB710FU_CR_OFF_PREV_MARK, prev, TB710FU_CRASH_MARK_LEN);
    tb710fu_cr_write_str(base, TB710FU_CR_OFF_LAST_MARK, tag, TB710FU_CRASH_MARK_LEN);
    const uint32_t seq = markSeqState
        ? (__atomic_fetch_add(markSeqState, 1u, __ATOMIC_RELAXED) + 1u)
        : (tb710fu_cr_rd32(base, TB710FU_CR_OFF_MARK_SEQ) + 1u);
    tb710fu_cr_wr32(base, TB710FU_CR_OFF_MARK_SEQ, seq);
    if (posState) {
        const uint8_t pfx[4] = {'[', 'M', ']', ' '};
        tb710fu_cr_append_bytes(base, posState, pfx, 4u);
        size_t n = 0u;
        while (n + 1u < TB710FU_CRASH_MARK_LEN && tag[n] != '\0') ++n;
        tb710fu_cr_append_bytes(base, posState, (const uint8_t *)tag, n);
        const uint8_t nl = '\n';
        tb710fu_cr_append_bytes(base, posState, &nl, 1u);
    }
    tb710fu_cr_dsb();
}

#endif
