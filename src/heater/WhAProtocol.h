#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "HeaterLimits.h"
namespace WhA {
constexpr size_t FrameSize = 20;
// Empirical byte-14 curve from soldering-iron references, not sensor calibration.
// Interpolate recorded points; extrapolate with the nearest endpoint slope.
inline double exhaustTemperatureC(uint8_t raw) {
    if (raw <= 12) return 25.0 * raw - 150.0;
    if (raw < 15) return 150.0 + (raw - 12) * 50.0 / 3.0;
    return 25.0 * raw - 175.0;
}

inline uint8_t checksum(const uint8_t *p) {
    uint8_t sum = 0;
    for (size_t i = 1; i < 18; ++i) sum ^= p[i];
    return sum;
}
inline bool valid(const uint8_t *p) {
    return ((p[0] == 0xFA && p[19] == 0xFB) ||
            (p[0] == 0xEA && p[19] == 0xEB)) && checksum(p) == p[18];
}
inline void statusRequest(uint8_t *p) {
    memset(p, 0, FrameSize);
    p[0] = 0xFA; p[1] = 0xC0; p[18] = 0xC0; p[19] = 0xFB;
}
inline void powerRequest(uint8_t *p, bool on) {
    statusRequest(p);
    p[1] = on ? 0xA1 : 0xA0;
    p[18] = checksum(p);
}
struct PowerCommand {
    enum Stage { None, Queued, Sent, Confirmed, Unconfirmed, Expired, WriteFailed };
    uint32_t id = 0, changedAt = 0;
    uint8_t code = 0;
    Stage stage = None;
    bool pending() const { return stage == Queued || stage == Sent; }
    bool queue(bool on, uint32_t now) {
        // A stop may replace a pending start; no automatic retry of either.
        if (pending() && (on || code == 0xA0)) return false;
        ++id; code = on ? 0xA1 : 0xA0; stage = Queued; changedAt = now;
        return true;
    }
    void sent(uint32_t now, bool complete) {
        stage = complete ? Sent : WriteFailed; changedAt = now;
    }
    void observe(const uint8_t *f, uint32_t now) {
        if (stage == Sent && f[0] == 0xEA && f[1] == code &&
            ((code == 0xA1 && f[3] == 0xF2) || (code == 0xA0 && (f[3] == 0xF0 || f[3] == 0xF1)))) {
            stage = Confirmed; changedAt = now;
        }
    }
    void expire(uint32_t now) {
        if (stage == Sent && now - changedAt >= 700) stage = Unconfirmed;
        else if (stage == Queued && now - changedAt >= 3000) stage = Expired;
    }
    const char *result() const {
        switch (stage) {
        case Queued: return "queued";
        case Sent: return "awaiting_reply";
        case Confirmed: return "confirmed";
        case Unconfirmed: return "unconfirmed";
        case Expired: return "expired_without_sending";
        case WriteFailed: return "write_failed";
        default: return "none";
        }
    }
};
// Observed B0 settings packet. Byte 6 is preserved as the captured constant 05.
inline bool validSettings(int program, int first, int second) {
    if (program < 0 || program > 2) return false;
    if (program == 0) return first >= 10 && first <= 90 && first % 10 == 0 && validTemperatureSetting(second);
    return validTemperatureSetting(first) && validTemperatureSetting(second) && second <= first;
}
inline void settingsRequest(uint8_t *p, uint8_t program, uint8_t first, uint8_t second) {
    memset(p, 0, FrameSize);
    p[0] = 0xFA; p[1] = 0xB0; p[3] = program; p[4] = first; p[5] = second;
    p[6] = 0x05; p[18] = checksum(p); p[19] = 0xFB;
}
struct SettingsCommand : PowerCommand {
    uint8_t program = 0, first = 0, second = 0;
    bool queueSettings(int mode, int a, int b, uint32_t now) {
        if (pending() || !validSettings(mode, a, b)) return false;
        ++id; code = 0xB0; program = mode; first = a; second = b;
        stage = Queued; changedAt = now; return true;
    }
    void observe(const uint8_t *f, uint32_t now) {
        if (stage != Sent || now - changedAt >= 700 || f[0] != 0xEA ||
            (f[1] != 0xB0 && f[1] != 0xC0) || f[4] != program) return;
        if ((program == 0 && f[8] == first && f[16] == second) ||
            (program != 0 && f[9] == first && f[10] == second)) {
            stage = Confirmed; changedAt = now;
        }
    }
};
inline const char *faultMessage(uint8_t code) {
    switch (code) {
    case 1: return "Ignition failed after two attempts";
    case 2: return "Overheat sensor open or short circuit";
    case 3: return "Supply voltage out of range";
    case 4: return "Overheating or dry running";
    case 5: return "Ignition sensor open or short circuit";
    case 6: return "Water temperature sensor open or short circuit";
    case 7: return "Fuel metering pump open or short circuit";
    case 8: return "Motor open or short circuit";
    case 9: return "Thermal cutout open or short circuit";
    default: return nullptr;
    }
}
// Sliding window also recovers after noise, a truncated capture or a bad frame.
class Parser {
public:
    uint32_t rejected = 0;
    bool push(uint8_t byte, uint8_t *frame) {
        if (length == FrameSize) { memmove(buffer, buffer + 1, FrameSize - 1); --length; }
        buffer[length++] = byte;
        if (length != FrameSize) return false;
        if (!valid(buffer)) {
            if (buffer[0] == 0xEA || buffer[0] == 0xFA) ++rejected;
            return false;
        }
        memcpy(frame, buffer, FrameSize); length = 0; return true;
    }
    void reset() { length = 0; }
private:
    uint8_t buffer[FrameSize] = {};
    size_t length = 0;
};
}
