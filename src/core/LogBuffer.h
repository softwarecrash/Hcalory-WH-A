#pragma once
#include <stdint.h>
#include <stddef.h>

struct LogChunk {
    char text[1025] = {};
    size_t length = 0;
    uint64_t next = 0;
    bool dropped = false;
};

// Fixed RAM budget. Callers serialize append/read; no allocation in this class.
class LogBuffer {
public:
    static constexpr size_t Capacity = 8192;
    void append(const uint8_t *data, size_t length) {
        for (size_t i = 0; i < length; ++i) bytes[end++ % Capacity] = data[i];
    }
    LogChunk read(uint64_t cursor) const {
        LogChunk result;
        const uint64_t oldest = end > Capacity ? end - Capacity : 0;
        if (cursor < oldest || cursor > end) {
            result.dropped = true;
            cursor = oldest;
        }
        // A ring overwrite may cut into a UTF-8 character.
        while (cursor < end && (bytes[cursor % Capacity] & 0xC0) == 0x80) ++cursor;
        while (cursor < end && result.length < sizeof(result.text) - 1)
            result.text[result.length++] = static_cast<char>(bytes[cursor++ % Capacity]);
        // Keep a character together when splitting the log into JSON chunks.
        while (cursor < end && result.length && (bytes[cursor % Capacity] & 0xC0) == 0x80) {
            --cursor;
            --result.length;
        }
        result.text[result.length] = 0;
        result.next = cursor;
        return result;
    }
private:
    uint8_t bytes[Capacity] = {};
    uint64_t end = 0;
};
