#include "heater/WhAProtocol.h"
#include "heater/HeaterPins.h"
#include <assert.h>
#include <stdio.h>

int main(int argc, char **argv) {
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    assert(WhA::validPins(4, 5, -1));
    assert(WhA::validPins(20, 21, 6));
    assert(!WhA::validPins(4, 4, -1));
    assert(!WhA::validPins(4, 5, 5));
    assert(!WhA::validPins(18, 5, -1));
    assert(!WhA::validPins(4, 19, -1));
    assert(!WhA::validPins(4, 5, 9));
    assert(!WhA::validPins(3, 5, -1));
    assert(!WhA::validPins(4, 5, 8));
#else
    assert(WhA::validPins(16, 17, 22));
    assert(WhA::validPins(25, 26, -1));
    assert(!WhA::validPins(16, 16, 22));
    assert(!WhA::validPins(16, 17, 16));
    assert(!WhA::validPins(16, 17, 21));
    assert(!WhA::validPins(6, 17, 22));
    assert(!WhA::validPins(16, 34, 22));
    assert(!WhA::validPins(-1, 17, 22));
#endif
    uint8_t query[20], output[20];
    WhA::statusRequest(query);
    assert(WhA::valid(query));
    assert(query[0] == 0xFA && query[1] == 0xC0 && query[6] == 0);
    assert(query[18] == 0xC0 && query[19] == 0xFB);
    uint8_t powerFrame[20];
    WhA::powerRequest(powerFrame, true);
    assert(WhA::valid(powerFrame) && powerFrame[1] == 0xA1 && powerFrame[18] == 0xA1);
    for (unsigned i = 2; i < 18; ++i) assert(powerFrame[i] == 0);
    WhA::powerRequest(powerFrame, false);
    assert(WhA::valid(powerFrame) && powerFrame[1] == 0xA0 && powerFrame[18] == 0xA0);
    WhA::PowerCommand command;
    assert(!command.pending());
    assert(command.queue(true, 100));
    assert(!command.queue(true, 101));
    command.sent(200, true);
    uint8_t reply[20] = {0xEA, 0xC0, 0, 0xF2};
    command.observe(reply, 300);
    assert(command.stage == WhA::PowerCommand::Sent); // unrelated poll is no acknowledgement
    reply[1] = 0xA1; reply[3] = 0xF0;
    command.observe(reply, 310);
    assert(command.stage == WhA::PowerCommand::Sent); // wrong state
    reply[3] = 0xF2;
    command.observe(reply, 320);
    assert(command.stage == WhA::PowerCommand::Confirmed);
    assert(command.queue(false, 400)); command.sent(410, true);
    reply[1] = 0xA0; reply[3] = 0xF0;
    command.observe(reply, 500);
    assert(command.stage == WhA::PowerCommand::Confirmed);
    assert(command.queue(true, 600));
    assert(command.queue(false, 610)); // stop replaces unsent start
    assert(command.code == 0xA0);
    command.expire(3610);
    assert(command.stage == WhA::PowerCommand::Expired);
    assert(command.queue(true, 4000)); command.sent(4010, true); command.expire(4710);
    assert(command.stage == WhA::PowerCommand::Unconfirmed && !command.pending());
    assert(command.queue(false, 5000)); command.sent(5010, false);
    assert(command.stage == WhA::PowerCommand::WriteFailed);
    assert(command.queue(true, 0xFFFFFF00)); command.sent(0xFFFFFF10, true); command.expire(0x00000200);
    assert(command.stage == WhA::PowerCommand::Unconfirmed); // millis wrap
    WhA::Parser parser;
    for (unsigned i = 0; i < 7; ++i) assert(!parser.push(0x33, output));
    for (unsigned i = 0; i < 20; ++i) assert(parser.push(query[i], output) == (i == 19));
    assert(!memcmp(query, output, 20));
    uint8_t corrupt[20]; memcpy(corrupt, query, 20); corrupt[4] ^= 1;
    for (uint8_t b : corrupt) assert(!parser.push(b, output));
    for (unsigned i = 0; i < 20; ++i) assert(parser.push(query[i], output) == (i == 19));
    assert(parser.rejected > 0);
    // Drop a partial frame on receive gap, then recover immediately.
    for (unsigned i = 0; i < 9; ++i) parser.push(query[i], output);
    parser.reset();
    for (unsigned i = 0; i < 20; ++i) assert(parser.push(query[i], output) == (i == 19));
    assert(WhA::faultMessage(7) && !strcmp(WhA::faultMessage(7), "Fuel metering pump open or short circuit"));
    for (unsigned i = 1; i <= 9; ++i) assert(WhA::faultMessage(i));
    assert(!WhA::faultMessage(0xF0) && !WhA::faultMessage(0xF2) && !WhA::faultMessage(10));
    unsigned frames = 0;
    if (argc > 1) {
        FILE *file = fopen(argv[1], "rb"); assert(file);
        uint8_t expected[20];
        while (fread(expected, 1, 20, file) == 20) {
            assert(WhA::valid(expected));
            for (unsigned i = 0; i < 20; ++i) assert(parser.push(expected[i], output) == (i == 19));
            assert(!memcmp(expected, output, 20)); ++frames;
        }
        fclose(file); assert(frames > 0);
    }
    printf("WH-A parser: query, noise, checksum rejection, resync, timeout reset, errors and %u capture frames passed.\n", frames);
}
