#include "LogSerial.h"

LogSerialStream LogSerial;

size_t LogSerialStream::write(const uint8_t *data, size_t length) {
    portENTER_CRITICAL(&mux);
    buffer.append(data, length);
    portEXIT_CRITICAL(&mux);
    // USB is best-effort: a host that does not read must never stall polling.
    // The full entry is already retained in the web log above.
    if (Serial) {
        const int room = Serial.availableForWrite();
        if (room > 0) {
            const size_t count = length < static_cast<size_t>(room) ? length : static_cast<size_t>(room);
            Serial.write(data, count);
        }
    }
    return length;
}

LogChunk LogSerialStream::read(uint64_t cursor) {
    portENTER_CRITICAL(&mux);
    const LogChunk chunk = buffer.read(cursor);
    portEXIT_CRITICAL(&mux);
    return chunk;
}
