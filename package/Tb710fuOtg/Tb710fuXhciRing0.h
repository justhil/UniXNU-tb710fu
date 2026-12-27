// SPDX-License-Identifier: BSD-2-Clause-Patent
// Portable xHCI Ring 0 (Interrupter Target = 0) TRB/TD and Slot Context rewriter.
// Verified against macOS 27.3 (26C5035r) AppleUSBXHCI arm64e binary:
//   AppleUSBXHCIRequest + 0x2c0 (#704) -> AppleUSBXHCITDQueue * (STAILQ_HEAD)
//   AppleUSBXHCITDQueue + 0x00         -> AppleUSBXHCITD *first
//   AppleUSBXHCITD      + 0x00         -> StandardUSBXHCITRB *trbs
//   AppleUSBXHCITD      + 0x08         -> uint32_t trbCount
//   AppleUSBXHCITD      + 0x18         -> AppleUSBXHCITD *next
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace tb710fu_xhci_ring0 {

constexpr size_t kReqTdQueueOffset = 0x2c0u;
constexpr uint32_t kMaxTdsPerRequest = 256u;
constexpr uint32_t kMaxTrbsPerTd = 256u;
constexpr uint32_t kInterrupterTargetMask = 0xffc00000u; // DW2[31:22]
constexpr uint32_t kTrbTypeShift = 10u;
constexpr uint32_t kTrbTypeMask = 0x3fu;

struct XhciTrb {
    uint32_t dw0;
    uint32_t dw1;
    uint32_t dw2;
    uint32_t dw3;
};
static_assert(sizeof(XhciTrb) == 16u, "xHCI TRB must be 16 bytes");

struct XhciTd {
    XhciTrb *trbs;      // +0x00
    uint32_t trbCount;  // +0x08
    uint32_t pad0c;     // +0x0c
    uint64_t phys;      // +0x10
    XhciTd *next;       // +0x18
};
static_assert(offsetof(XhciTd, trbs) == 0x00u, "XhciTd.trbs offset mismatch");
static_assert(offsetof(XhciTd, trbCount) == 0x08u, "XhciTd.trbCount offset mismatch");
static_assert(offsetof(XhciTd, next) == 0x18u, "XhciTd.next offset mismatch");

struct XhciTdQueue {
    XhciTd *first;      // +0x00
    XhciTd **last;      // +0x08
};

// xHCI 1.2 §6.4.1 transfer-ring TRB types that carry Interrupter Target in DW2[31:22]:
//   1=Normal, 2=Setup Stage, 3=Data Stage, 4=Status Stage,
//   5=Isoch, 6=Link, 7=Event Data, 8=No Op (Transfer Ring).
inline bool isTransferRingTrbType(uint32_t trbType)
{
    return trbType >= 1u && trbType <= 8u;
}

// Validate the entire TD chain before touching any TRB, then clear DW2[31:22]
// (Interrupter Target -> 0) on every valid transfer-ring TRB in the request.
// Returns true if the request TD chain passed validation (even if 0 TRBs needed rewriting).
inline bool redirectRequestToRing0(void *request, uint32_t *outRewritten = nullptr)
{
    if (outRewritten) *outRewritten = 0u;
    if (!request) return false;

    const auto *reqBytes = static_cast<const uint8_t *>(request);
    XhciTdQueue *queue = nullptr;
    memcpy(&queue, reqBytes + kReqTdQueueOffset, sizeof(queue));
    if (!queue || !queue->first) return false;

    // Pass 1: validate whole TD list (bounds + self-loop/cycle guard) before modifying.
    uint32_t tdCount = 0u;
    for (XhciTd *td = queue->first; td != nullptr; td = td->next) {
        if (++tdCount > kMaxTdsPerRequest) return false;
        if (!td->trbs || td->trbCount == 0u || td->trbCount > kMaxTrbsPerTd) return false;
        if (td->next == td) return false;
    }

    // Pass 2: clear Interrupter Target (DW2[31:22]) -> 0 on transfer-ring TRBs.
    uint32_t rewritten = 0u;
    for (XhciTd *td = queue->first; td != nullptr; td = td->next) {
        volatile XhciTrb *trbs = td->trbs;
        const uint32_t count = td->trbCount;
        for (uint32_t i = 0u; i < count; ++i) {
            const uint32_t dw3 = trbs[i].dw3;
            const uint32_t trbType = (dw3 >> kTrbTypeShift) & kTrbTypeMask;
            if (trbType == 0u) break; // unused tail slot inside TD buffer
            if (isTransferRingTrbType(trbType)) {
                const uint32_t dw2 = trbs[i].dw2;
                if (dw2 & kInterrupterTargetMask) {
                    trbs[i].dw2 = dw2 & ~kInterrupterTargetMask;
                    ++rewritten;
                }
            }
        }
    }
    if (outRewritten) *outRewritten = rewritten;
    return true;
}

// Clear DW2[31:22] (Interrupter Target -> 0) in place on a live xHCI Slot Context.
// In-place update is safe for both 32-byte and 64-byte context sizes (CSZ=0/1) and
// preserves AppleUSBXHCICommandRing::setAddress() writeback to Slot Context DW3.
inline bool redirectSlotContextInPlaceToRing0(void *slotContext)
{
    if (!slotContext) return false;
    auto *words = static_cast<volatile uint32_t *>(slotContext);
    const uint32_t dw2 = words[2];
    if ((dw2 & kInterrupterTargetMask) == 0u) return false;
    words[2] = dw2 & ~kInterrupterTargetMask;
    return true;
}

} // namespace tb710fu_xhci_ring0
