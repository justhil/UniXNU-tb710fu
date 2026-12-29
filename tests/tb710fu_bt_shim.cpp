// Build with -idirafter tests/stubs -Ipackage/Tb710fuBluetooth.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "Tb710fuBluetoothHciShim.h"

static std::vector<uint8_t> wire;
static size_t pos, limit;
static uint32_t take(uint8_t *out, uint32_t n) {
    if (n > limit - pos) n = uint32_t(limit - pos);
    memcpy(out, wire.data() + pos, n);
    pos += n;
    return n;
}

static void reopenMidFrame() {
    Tb710fuBtVscShim s = {};
    using Bytes = std::vector<uint8_t>;
    const Bytes next{4, 14, 4, 1, 5, 0x20, 0};
    // Include all three IBS control bytes and an event-shaped payload.
    const Bytes body{0xfe, 0xfd, 0xfc, 4, 14, 4, 1, 5, 0x20, 0};
    const auto len = uint8_t(body.size());
    for (Bytes old : {Bytes{4, 0xff, len}, Bytes{2, 1, 0, len, 0},
                      Bytes{3, 1, 0, len}, Bytes{5, 1, 0, len, 0xc0}, next}) {
        if (old != next) old.insert(old.end(), body.begin(), body.end());
        for (size_t cut = 1; cut < old.size(); ++cut) {
            s.reset();
            for (size_t i = 0; i < cut; ++i) (void)s.filterRxByte(s.rxFramer, old[i], true);
            assert(s.rxFramer.pos && s.enqueueRx(old.data(), cut));
            s.changeTtySession();
            assert(!s.rxLen && !s.evCapLen && !s.hasRandomAddress);
            for (size_t i = cut; i < old.size(); ++i) {
                if (i == cut + 1) s.changeTtySession(); // rapid second reopen
                assert(s.discardPreviousByte(old[i]));
            }
            assert(!s.rxFramer.pos && !s.hasRandomAddress);
            for (auto b : next) {
                assert(!s.discardPreviousByte(b));
                assert(s.filterRxByte(s.rxFramer, b, true) == b);
            }
            assert(!s.rxFramer.pos && s.hasRandomAddress);
        }
    }
}

#include "tb710fu_bt_extended.inc"

int main() {
    extendedDiscovery();
    reopenMidFrame();
    assert(Tb710fuBtVscShim::commandWritten(4, 4));
    assert(!Tb710fuBtVscShim::commandWritten(0, 4));
    assert(!Tb710fuBtVscShim::commandWritten(-1, 4));
    assert(!Tb710fuBtVscShim::commandWritten(3, 4));
    Tb710fuBtVscShim shim = {};
    shim.reset();
    auto complete = [&](uint16_t op, uint8_t status) {
        uint8_t ev[] = {4, 14, 4, 1, uint8_t(op), uint8_t(op >> 8), status};
        for (auto b : ev) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
    };
    auto checkScan = [&](bool random) {
        uint8_t legacy[7] = {1, 16, 0, 16, 0, 1, 0};
        uint8_t extended[8] = {3, 0, 1, 1, 16, 0, 16, 0};
        shim.sanitizeStandardCmd(0x200b, legacy, sizeof(legacy));
        shim.sanitizeStandardCmd(0x2041, extended, sizeof(extended));
        assert(legacy[5] == (random ? 1 : 0));
        assert(extended[0] == (random ? 3 : 2));
    };
    uint8_t addr[7] = {};
    shim.sanitizeStandardCmd(0x2035, addr, 7);
    complete(0x2035, 0);
    checkScan(false);
    shim.sanitizeStandardCmd(0x2005, addr, 6);
    complete(0x2005, 12);
    checkScan(false);
    complete(0x2005, 0);
    checkScan(true);
    complete(0x0c03, 0);
    checkScan(false);
    for (uint8_t type : {2, 5}) {
        for (size_t chunk : {1, 64, 511, 512, 2048, 4096}) {
            shim.reset();
            wire = {type, 1, 0, 0x20, 0x10};
            for (unsigned i = 0; i < 0x1020; ++i) wire.push_back(uint8_t(i));
            wire.insert(wire.end(), {1, 3, 12, 0});
            pos = limit = 0;
            std::vector<uint8_t> out;
            while (limit < wire.size()) {
                limit += chunk;
                if (limit > wire.size()) limit = wire.size();
                while (shim.pullFrame(take)) {
                    assert(shim.txReady);
                    out.insert(out.end(), shim.txBuf, shim.txBuf + shim.txHave);
                    shim.consumeForwarded();
                }
            }
            assert(out == wire && shim.txHave == 0 && shim.txStreamRemain == 0);
        }
    }

    // LE 2M PHY recognition & compatibility (no global masking).
    shim.reset();
    shim.curTimeNs = 1000000000ull;
    {
        // 1. Local Supported Features (0x2003) must pass through intact (LE 2M PHY NOT masked).
        const uint8_t featEv[] = {
            0x04, 0x0e, 0x0c, 0x01, 0x03, 0x20, 0x00,
            0xff, 0xdf, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (size_t i = 0; i < sizeof(featEv); ++i)
            assert(shim.filterRxByte(shim.rxFramer, featEv[i], true) == featEv[i]);
    }
    {
        // 2. LE_Set_Event_Mask (0x2001) ensures bit 11 (LE PHY Update Complete) and bit 6 (DLE)
        //    are enabled and masks unsupported BT 5.4 PAwR bit 40.
        uint8_t evMask[8] = {0x3b, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2001, evMask, sizeof(evMask));
        assert((evMask[0] & 0x40u) == 0x40u);
        assert((evMask[1] & 0x08u) == 0x08u);
        assert((evMask[5] & 0x01u) == 0x00u);

        // LE_Set_Default_PHY (0x2031) passes through intact.
        uint8_t defPhy[3] = {0x00, 0x03, 0x02};
        shim.sanitizeStandardCmd(0x2031, defPhy, sizeof(defPhy));
        assert(defPhy[1] == 0x03 && defPhy[2] == 0x02);
    }
    {
        // 3. Peer supporting 2M PHY (handle 0x0002, f1=0xd1): 0x2032 passes 2M through intact,
        //    deferred DLE/PHY link-ready events stay out of rxBuf until flushDeferredRx(),
        //    and real LE_PHY_Update_Complete cancels the watchdog.
        const uint8_t remFeat2m[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x02, 0x00,
            0xeb, 0xd1, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeat2m) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(shim.rxLen == 0u);
        assert(shim.deferredRxLen == 23u);
        // Must not flush mid-frame.
        shim.rxFramer.pos = 1;
        assert(!shim.flushDeferredRx());
        shim.rxFramer.pos = 0;
        assert(shim.flushDeferredRx());
        assert(shim.deferredRxLen == 0u && shim.rxLen == 23u);
        shim.rxHead = shim.rxLen = 0;

        uint8_t setPhy[7] = {0x02, 0x00, 0x00, 0x02, 0x03, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2032, setPhy, sizeof(setPhy));
        assert(setPhy[3] == 0x02 && setPhy[4] == 0x03);

        const uint8_t phyUpd[] = {0x04, 0x3e, 0x06, 0x0c, 0x00, 0x02, 0x00, 0x02, 0x02};
        for (auto b : phyUpd) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(shim.curTimeNs + 5000000000ull));
    }
    {
        // 4. Peer NOT supporting 2M PHY (handle 0x0003, f1=0xd0): 0x2032 strips 2M -> 1M only
        //    for that handle; if controller never sends 0x3e/0x0c, 2s watchdog synthesizes it.
        const uint8_t remFeat1m[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x03, 0x00,
            0xeb, 0xd0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeat1m) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(shim.deferredRxLen == 14u); // DLE only (no 2M)
        assert(shim.flushDeferredRx());
        assert(shim.rxLen == 14u);
        shim.rxHead = shim.rxLen = 0;

        shim.curTimeNs = 10000000000ull;
        uint8_t setPhy[7] = {0x03, 0x00, 0x00, 0x02, 0x03, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2032, setPhy, sizeof(setPhy));
        assert(setPhy[3] == 0x01 && setPhy[4] == 0x01);

        // Before 2s: no synthetic event.
        assert(!shim.tickPhyTimeouts(11500000000ull));
        // Mid-H4-frame: must wait for frame boundary.
        shim.rxFramer.pos = 2;
        assert(!shim.tickPhyTimeouts(12500000000ull));
        shim.rxFramer.pos = 0;
        // At frame boundary after 2s: synthesizes exact 9-byte LE_PHY_Update_Complete.
        assert(shim.tickPhyTimeouts(12500000000ull));
        assert(shim.rxLen == 9u);
        uint8_t syn[9] = {};
        for (size_t i = 0; i < 9u; ++i) syn[i] = shim.rxBuf[(shim.rxHead + i) % sizeof(shim.rxBuf)];
        assert(syn[0] == 0x04 && syn[1] == 0x3e && syn[2] == 0x06 && syn[3] == 0x0c &&
               syn[4] == 0x00 && syn[5] == 0x03 && syn[6] == 0x00 &&
               syn[7] == 0x01 && syn[8] == 0x01);
        // Does not fire twice.
        assert(!shim.tickPhyTimeouts(15000000000ull));
    }
    {
        // 5. Disconnection Complete (0x05) cancels pending PHY watchdog.
        shim.curTimeNs = 20000000000ull;
        uint8_t setPhy[7] = {0x04, 0x00, 0x00, 0x02, 0x02, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2032, setPhy, sizeof(setPhy));
        const uint8_t disc[] = {0x04, 0x05, 0x04, 0x00, 0x04, 0x00, 0x13};
        for (auto b : disc) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(25000000000ull));
    }
    {
        // 6. LE ACL TX PB=0b10 normalized to PB=0b00 for known LE handles only;
        //    Classic handles and PB=0b01 continuation packets remain untouched.
        shim.reset();
        const uint8_t leConn[] = {
            0x04, 0x3e, 0x13, 0x01, 0x00, 0x40, 0x00, 0x00, 0x01,
            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x18, 0x00, 0x00, 0x00, 0xc8, 0x00, 0x00,
        };
        for (auto b : leConn) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);

        // LE handle 0x0040 with PB=0b10 (0x20) -> PB=0b00 (0x00)
        wire = {0x02, 0x40, 0x20, 0x04, 0x00, 0x01, 0x02, 0x03, 0x04};
        pos = 0; limit = wire.size();
        assert(shim.pullFrame(take) == 1);
        assert(shim.txBuf[2] == 0x00u && shim.leAclPbFixed == 1u);
        shim.consumeForwarded();

        // LE handle 0x0040 with PB=0b01 (0x10) -> untouched
        wire = {0x02, 0x40, 0x10, 0x02, 0x00, 0xaa, 0xbb};
        pos = 0; limit = wire.size();
        assert(shim.pullFrame(take) == 1);
        assert(shim.txBuf[2] == 0x10u && shim.leAclPbFixed == 1u);
        shim.consumeForwarded();

        // Classic handle 0x000b with PB=0b10 (0x20) -> untouched
        wire = {0x02, 0x0b, 0x20, 0x02, 0x00, 0xcc, 0xdd};
        pos = 0; limit = wire.size();
        assert(shim.pullFrame(take) == 1);
        assert(shim.txBuf[2] == 0x20u && shim.leAclPbFixed == 1u);
        shim.consumeForwarded();
    }

    // LE Data Length Change (DLE) watchdog tests (prevents LE_READY_WAIT_FOR_LENGTH stalls).
    {
        shim.reset();
        // 6. Real 0x3e/0x07 cancels the DLE watchdog and records negotiated octets/times.
        shim.curTimeNs = 30000000000ull;
        uint8_t setLen[6] = {0x05, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setLen, sizeof(setLen));
        const uint8_t realDle[] = {
            0x04, 0x3e, 0x0b, 0x07,
            0x05, 0x00,
            0xfb, 0x00, 0x48, 0x08,
            0xfb, 0x00, 0x48, 0x08,
        };
        for (auto b : realDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(35000000000ull));
        auto *c = shim.findLeConn(0x0005, false);
        assert(c && c->curTxOctets == 251 && c->curTxTime == 2120 &&
               c->curRxOctets == 251 && c->curRxTime == 2120);
    }
    {
        shim.reset();
        // 7. Missing 0x3e/0x07 waits until 2s and H4 frame boundary, then synthesizes exact
        //    14-byte default (27/328/27/328) LE Data Length Change once.
        shim.curTimeNs = 40000000000ull;
        uint8_t setLen[6] = {0x08, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setLen, sizeof(setLen));
        assert(!shim.tickPhyTimeouts(41500000000ull));
        shim.rxFramer.pos = 3;
        assert(!shim.tickPhyTimeouts(42500000000ull));
        shim.rxFramer.pos = 0;
        assert(shim.tickPhyTimeouts(42500000000ull));
        assert(shim.rxLen == 14u);
        uint8_t syn[14] = {};
        for (size_t i = 0; i < 14u; ++i) syn[i] = shim.rxBuf[(shim.rxHead + i) % sizeof(shim.rxBuf)];
        assert(syn[0] == 0x04 && syn[1] == 0x3e && syn[2] == 0x0b && syn[3] == 0x07 &&
               syn[4] == 0x08 && syn[5] == 0x00 &&
               syn[6] == 27 && syn[7] == 0 && syn[8] == 0x48 && syn[9] == 0x01 &&
               syn[10] == 27 && syn[11] == 0 && syn[12] == 0x48 && syn[13] == 0x01);
        assert(!shim.tickPhyTimeouts(45000000000ull));
    }
    {
        shim.reset();
        // 8. Non-zero CC for 0x2022 cancels pending DLE watchdog.
        shim.curTimeNs = 50000000000ull;
        uint8_t setLen[6] = {0x09, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setLen, sizeof(setLen));
        const uint8_t ccErr[] = {0x04, 0x0e, 0x06, 0x01, 0x22, 0x20, 0x12, 0x09, 0x00};
        for (auto b : ccErr) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(55000000000ull));
    }
    {
        shim.reset();
        // 9. Disconnection Complete (0x05) cancels pending DLE watchdog.
        shim.curTimeNs = 60000000000ull;
        uint8_t setLen[6] = {0x0a, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setLen, sizeof(setLen));
        const uint8_t disc[] = {0x04, 0x05, 0x04, 0x00, 0x0a, 0x00, 0x16};
        for (auto b : disc) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(65000000000ull));
    }
    {
        shim.reset();
        // 10. Peer advertising DLE (f0=0x3d) with NO 0x2022 command arms the 2s DLE watchdog
        //     from LE Read Remote Features Complete (0x3e/0x04).
        shim.curTimeNs = 70000000000ull;
        const uint8_t remFeatDle[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x0b, 0x00,
            0x3d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeatDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(71500000000ull));
        shim.rxFramer.pos = 1;
        assert(!shim.tickPhyTimeouts(72500000000ull));
        shim.rxFramer.pos = 0;
        assert(shim.tickPhyTimeouts(72500000000ull));
        assert(shim.rxLen == 14u);
        uint8_t syn[14] = {};
        for (size_t i = 0; i < 14u; ++i) syn[i] = shim.rxBuf[(shim.rxHead + i) % sizeof(shim.rxBuf)];
        assert(syn[0] == 0x04 && syn[1] == 0x3e && syn[2] == 0x0b && syn[3] == 0x07 &&
               syn[4] == 0x0b && syn[5] == 0x00 &&
               syn[6] == 27 && syn[7] == 0 && syn[8] == 0x48 && syn[9] == 0x01 &&
               syn[10] == 27 && syn[11] == 0 && syn[12] == 0x48 && syn[13] == 0x01);
        for (auto b : remFeatDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(76000000000ull));
        assert(shim.rxLen == 14u && shim.deferredRxLen == 0);
    }
    {
        shim.reset();
        // 11. Peer NOT advertising DLE (f0=0x01) does NOT arm the DLE watchdog.
        shim.curTimeNs = 80000000000ull;
        const uint8_t remFeatNoDle[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x0c, 0x00,
            0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeatNoDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(85000000000ull));
    }
    {
        shim.reset();
        // 12. Real 0x3e/0x07 arriving BEFORE 0x3e/0x04 sets readySeen so 0x3e/0x04 does NOT arm it.
        shim.curTimeNs = 90000000000ull;
        const uint8_t realDle[] = {
            0x04, 0x3e, 0x0b, 0x07,
            0x0d, 0x00,
            0xfb, 0x00, 0x48, 0x08,
            0xfb, 0x00, 0x48, 0x08,
        };
        for (auto b : realDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        const uint8_t remFeatDle[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x0d, 0x00,
            0x3d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeatDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(95000000000ull));
    }
    puts("BT shim PASS");
}
