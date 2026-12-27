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

int main() {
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
        // 2. LE_Set_Event_Mask (0x2001) ensures bit 11 (LE PHY Update Complete) is enabled.
        uint8_t evMask[8] = {0xff, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2001, evMask, sizeof(evMask));
        assert((evMask[1] & 0x08u) == 0x08u);

        // LE_Set_Default_PHY (0x2031) passes through intact.
        uint8_t defPhy[3] = {0x00, 0x03, 0x02};
        shim.sanitizeStandardCmd(0x2031, defPhy, sizeof(defPhy));
        assert(defPhy[1] == 0x03 && defPhy[2] == 0x02);
    }
    {
        // 3. Peer supporting 2M PHY (handle 0x0002, f1=0xd1): 0x2032 passes 2M through intact,
        //    and real LE_PHY_Update_Complete cancels the watchdog.
        const uint8_t remFeat2m[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x02, 0x00,
            0xeb, 0xd1, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeat2m) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);

        uint8_t setPhy[7] = {0x02, 0x00, 0x00, 0x02, 0x03, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2032, setPhy, sizeof(setPhy));
        assert(setPhy[3] == 0x02 && setPhy[4] == 0x03);

        const uint8_t phyUpd[] = {0x04, 0x3e, 0x06, 0x0c, 0x00, 0x02, 0x00, 0x02, 0x02};
        for (auto b : phyUpd) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        const uint8_t dleUpd[] = {
            0x04, 0x3e, 0x0b, 0x07, 0x02, 0x00,
            0xfb, 0x00, 0x48, 0x08, 0xfb, 0x00, 0x48, 0x08
        };
        for (auto b : dleUpd) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(shim.curTimeNs + 5000000000ull));
    }
    {
        // 4. Peer NOT supporting 2M PHY or EDL (handle 0x0003, f0=0xcb, f1=0xd0): 0x2032 strips
        //    2M -> 1M only for that handle; if controller never sends 0x3e/0x0c, 2s watchdog synthesizes it.
        const uint8_t remFeat1m[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x03, 0x00,
            0xcb, 0xd0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : remFeat1m) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);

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
        // 6. LE_Set_Event_Mask (0x2001) keeps both LE Data Length Change (bit 6 = 0x40)
        //    and LE PHY Update Complete (bit 11 = 0x0800) enabled.
        uint8_t mask[8] = {0x1f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
        shim.sanitizeStandardCmd(0x2001, mask, sizeof(mask));
        assert((mask[0] & 0x40u) == 0x40u);
        assert((mask[1] & 0x08u) == 0x08u);
    }
    {
        // 7. LE_Set_Data_Length (0x2022) watchdog: synthesizes 14-byte LE Data Length Change
        //    (27B / 328us) after 300ms at H4 frame boundary when controller never emits 0x3e/0x07.
        shim.reset();
        shim.curTimeNs = 30000000000ull;
        uint8_t setDle[6] = {0x0e, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setDle, sizeof(setDle));
        assert(!shim.tickPhyTimeouts(30200000000ull)); // before 300ms
        shim.rxFramer.pos = 1;
        assert(!shim.tickPhyTimeouts(30400000000ull)); // mid-frame blocked
        shim.rxFramer.pos = 0;
        assert(shim.tickPhyTimeouts(30400000000ull));
        assert(shim.rxLen == 14u);
        uint8_t syn[14] = {};
        for (size_t i = 0; i < 14u; ++i) syn[i] = shim.rxBuf[(shim.rxHead + i) % sizeof(shim.rxBuf)];
        assert(syn[0] == 0x04 && syn[1] == 0x3e && syn[2] == 0x0b && syn[3] == 0x07 &&
               syn[4] == 0x0e && syn[5] == 0x00 &&
               syn[6] == 0x1b && syn[7] == 0x00 && syn[8] == 0x48 && syn[9] == 0x01 &&
               syn[10] == 0x1b && syn[11] == 0x00 && syn[12] == 0x48 && syn[13] == 0x01);
        assert(!shim.tickPhyTimeouts(35000000000ull)); // never fires twice
    }
    {
        // 8. Real LE Data Length Change (0x3e/0x07) cancels pending DLE watchdog.
        shim.reset();
        shim.curTimeNs = 40000000000ull;
        uint8_t setDle[6] = {0x05, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setDle, sizeof(setDle));
        const uint8_t realDle[14] = {
            0x04, 0x3e, 0x0b, 0x07, 0x05, 0x00,
            0xfb, 0x00, 0x48, 0x08, 0xfb, 0x00, 0x48, 0x08
        };
        for (auto b : realDle) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(45000000000ull));
    }
    {
        // 9. Non-zero Command Complete for 0x2022 expedites fallback immediately;
        //    Disconnection Complete cancels a pending DLE watchdog.
        shim.reset();
        shim.curTimeNs = 50000000000ull;
        uint8_t setDle1[6] = {0x06, 0x00, 0xfb, 0x00, 0x48, 0x08};
        uint8_t setDle2[6] = {0x07, 0x00, 0xfb, 0x00, 0x48, 0x08};
        shim.sanitizeStandardCmd(0x2022, setDle1, sizeof(setDle1));
        shim.sanitizeStandardCmd(0x2022, setDle2, sizeof(setDle2));
        // Disconnect handle 0x0007 -> cancels its fallback
        const uint8_t disc7[] = {0x04, 0x05, 0x04, 0x00, 0x07, 0x00, 0x13};
        for (auto b : disc7) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        // Error CC for handle 0x0006 -> expedites fallback without waiting 500ms
        const uint8_t ccErr[] = {0x04, 0x0e, 0x06, 0x01, 0x22, 0x20, 0x1a, 0x06, 0x00};
        for (auto b : ccErr) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(shim.tickPhyTimeouts(50001000000ull));
        assert(shim.rxLen == 14u);
        assert(shim.rxBuf[(shim.rxHead + 4u) % sizeof(shim.rxBuf)] == 0x06u);
        assert(!shim.tickPhyTimeouts(55000000000ull));
    }
    {
        // 10. Real-world BLE HID mouse (Telink f0=0x3d EDL=1, f1=0x00 2M=0) where macOS bluetoothd
        //     enters LE_READY_WAIT_FOR_LENGTH directly upon 0x3e/0x04 without sending 0x2022:
        //     300ms synthesizes 14B 0x3e/0x07 DLE, 400ms synthesizes 9B 0x3e/0x0c 1M PHY.
        //     Meanwhile 2M non-EDL keyboard (f0=0x05 f1=0x41) with real PHY event emits nothing.
        shim.reset();
        shim.curTimeNs = 60000000000ull;
        const uint8_t kbdPhy[] = {0x04, 0x3e, 0x06, 0x0c, 0x00, 0x01, 0x00, 0x02, 0x02};
        for (auto b : kbdPhy) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        const uint8_t kbdFeat[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x01, 0x00,
            0x05, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : kbdFeat) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        const uint8_t mouseFeat[] = {
            0x04, 0x3e, 0x0c, 0x04, 0x00, 0x02, 0x00,
            0x3d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        };
        for (auto b : mouseFeat) assert(shim.filterRxByte(shim.rxFramer, b, true) == b);
        assert(!shim.tickPhyTimeouts(60250000000ull));
        assert(shim.tickPhyTimeouts(60350000000ull)); // +350ms -> DLE 14B for handle 0x0002
        assert(shim.rxLen == 14u);
        assert(shim.rxBuf[(shim.rxHead + 3u) % sizeof(shim.rxBuf)] == 0x07u);
        assert(shim.rxBuf[(shim.rxHead + 4u) % sizeof(shim.rxBuf)] == 0x02u);
        shim.rxLen = 0; shim.rxHead = 0;
        assert(shim.tickPhyTimeouts(60450000000ull)); // +450ms -> 1M PHY 9B for handle 0x0002
        assert(shim.rxLen == 9u);
        assert(shim.rxBuf[(shim.rxHead + 3u) % sizeof(shim.rxBuf)] == 0x0cu);
        assert(shim.rxBuf[(shim.rxHead + 5u) % sizeof(shim.rxBuf)] == 0x02u);
        assert(shim.rxBuf[(shim.rxHead + 7u) % sizeof(shim.rxBuf)] == 0x01u);
        assert(!shim.tickPhyTimeouts(65000000000ull)); // nothing for keyboard 0x0001, no repeat
    }
    puts("BT shim PASS");
}
