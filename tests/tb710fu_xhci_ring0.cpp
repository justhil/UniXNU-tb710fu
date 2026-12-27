// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host unit tests for TB710FU xHCI Ring 0 (Interrupter Target = 0) TRB/TD & Slot Context rewriter.
#include "Tb710fuXhciRing0.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

using namespace tb710fu_xhci_ring0;

namespace {

struct FakeRequest {
    uint8_t prefix[kReqTdQueueOffset];
    XhciTdQueue *tdQueue;
};

static uint32_t makeDw3(uint32_t trbType, uint32_t flags = 0x21u /* IOC + C */)
{
    return (trbType << kTrbTypeShift) | flags;
}

static void testMultiTdAndLinkRewrite()
{
    XhciTrb trbs1[4] = {};
    // Normal TRB targeting Interrupter 1 (0x00400000), length=8, tdSize=3
    trbs1[0] = { 0x11223344u, 0x00000008u, (1u << 22) | (3u << 17) | 8u, makeDw3(1u) };
    // Link TRB targeting Interrupter 1, TC=1, IOC=1
    trbs1[1] = { 0x55667788u, 0x00000008u, (1u << 22), makeDw3(6u, 0x22u) };
    // Unused tail slot (type=0) — loop stops here, must stay untouched
    trbs1[2] = { 0u, 0u, (5u << 22) | 0x123u, 0u };

    XhciTrb trbs2[3] = {};
    // Setup + Data + Status control transfer targeting Interrupter 1
    trbs2[0] = { 0x00010680u, 0x00080000u, (1u << 22) | 8u, makeDw3(2u, 0x40u) };
    trbs2[1] = { 0x99aabbccu, 0x00000008u, (1u << 22) | 64u, makeDw3(3u, 0x10000u) };
    trbs2[2] = { 0u, 0u, (1u << 22), makeDw3(4u, 0x20u) };

    XhciTd td2 = { trbs2, 3u, 0u, 0x80002000ULL, nullptr };
    XhciTd td1 = { trbs1, 4u, 0u, 0x80001000ULL, &td2 };
    XhciTdQueue q = { &td1, &td2.next };

    FakeRequest req = {};
    req.tdQueue = &q;

    uint32_t rewritten = 0;
    assert(redirectRequestToRing0(&req, &rewritten));
    assert(rewritten == 5u);

    // Check DW2[31:22] cleared and low 22 bits + DW0/DW1/DW3 preserved verbatim
    assert(trbs1[0].dw0 == 0x11223344u && trbs1[0].dw1 == 0x00000008u);
    assert(trbs1[0].dw2 == ((3u << 17) | 8u));
    assert(trbs1[0].dw3 == makeDw3(1u));

    assert(trbs1[1].dw2 == 0u);
    assert(trbs1[1].dw3 == makeDw3(6u, 0x22u));

    // Unused tail slot untouched
    assert(trbs1[2].dw2 == ((5u << 22) | 0x123u));

    assert(trbs2[0].dw2 == 8u);
    assert(trbs2[1].dw2 == 64u);
    assert(trbs2[2].dw2 == 0u);
}

static void testIsochTarget2Rewrite()
{
    XhciTrb trbs[2] = {};
    trbs[0] = { 0xdeadbeefu, 0x8u, (2u << 22) | 192u, makeDw3(5u, 0x80000020u) };
    trbs[1] = { 0xcafebabeu, 0x8u, (2u << 22), makeDw3(7u, 0x20u) }; // Event Data

    XhciTd td = { trbs, 2u, 0u, 0x80003000ULL, nullptr };
    XhciTdQueue q = { &td, &td.next };
    FakeRequest req = {};
    req.tdQueue = &q;

    uint32_t rewritten = 0;
    assert(redirectRequestToRing0(&req, &rewritten));
    assert(rewritten == 2u);
    assert(trbs[0].dw2 == 192u);
    assert(trbs[1].dw2 == 0u);
}

static void testValidationRejectsMalformedWithoutPartialWrite()
{
    XhciTrb trbs1[1] = { { 0u, 0u, (1u << 22) | 16u, makeDw3(1u) } };
    XhciTd badTd = { nullptr, 4u, 0u, 0u, nullptr };
    XhciTd goodTd = { trbs1, 1u, 0u, 0u, &badTd };
    XhciTdQueue q = { &goodTd, &badTd.next };
    FakeRequest req = {};
    req.tdQueue = &q;

    uint32_t rewritten = 99;
    assert(!redirectRequestToRing0(&req, &rewritten));
    assert(rewritten == 0u);
    // Must not have modified goodTd because badTd failed pass-1 validation!
    assert(trbs1[0].dw2 == ((1u << 22) | 16u));

    // Self-loop rejected
    goodTd.next = &goodTd;
    assert(!redirectRequestToRing0(&req, &rewritten));

    // Null request / null queue rejected
    assert(!redirectRequestToRing0(nullptr, &rewritten));
    req.tdQueue = nullptr;
    assert(!redirectRequestToRing0(&req, &rewritten));
}

static void testSlotContextCopyAndClear()
{
    uint32_t src[8] = {
        0x08200000u,
        0x00010000u,
        (1u << 22) | 0x00001234u, // Interrupter Target = 1 + TT fields
        0x00000000u,
        0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u,
    };
    uint32_t dst[8] = {};
    assert(redirectSlotContextToRing0(src, dst));
    // Source must remain unmodified!
    assert(src[2] == ((1u << 22) | 0x00001234u));
    // Copy must clear only DW2[31:22] and preserve all other fields
    assert(dst[0] == src[0] && dst[1] == src[1] && dst[3] == src[3]);
    assert(dst[2] == 0x00001234u);
    assert(dst[7] == src[7]);

    // Already Target 0 -> returns false
    uint32_t dst2[8] = {};
    assert(!redirectSlotContextToRing0(dst, dst2));
    assert(dst2[2] == 0x00001234u);
}

} // namespace

int main()
{
    testMultiTdAndLinkRewrite();
    testIsochTarget2Rewrite();
    testValidationRejectsMalformedWithoutPartialWrite();
    testSlotContextCopyAndClear();
    printf("tb710fu_xhci_ring0: all tests PASS\n");
    return 0;
}
