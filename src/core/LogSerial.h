#pragma once
#include <Arduino.h>
#include "LogBuffer.h"

class LogSerialStream : public Print {
public:
    using Print::write;
    size_t write(uint8_t byte) override { return write(&byte, 1); }
    size_t write(const uint8_t *data, size_t length) override;
    LogChunk read(uint64_t cursor);
private:
    LogBuffer buffer;
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
};
extern LogSerialStream LogSerial;
