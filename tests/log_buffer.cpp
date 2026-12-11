#include "core/LogBuffer.h"
#include <assert.h>
#include <string>
#include <stdio.h>

int main() {
    LogBuffer buffer;
    assert(buffer.read(0).length == 0);
    std::string source;
    for (unsigned i = 0; i < 12000; ++i) source += static_cast<char>('A' + i % 26);
    buffer.append(reinterpret_cast<const uint8_t *>(source.data()), source.size());
    auto chunk = buffer.read(0);
    assert(chunk.dropped && chunk.next == 12000 - LogBuffer::Capacity + 1024);
    std::string recovered(chunk.text, chunk.length);
    while (chunk.next < source.size()) {
        chunk = buffer.read(chunk.next);
        assert(!chunk.dropped && chunk.length);
        recovered.append(chunk.text, chunk.length);
    }
    assert(recovered == source.substr(source.size() - LogBuffer::Capacity));
    assert(buffer.read(chunk.next).length == 0);
    assert(buffer.read(999999).dropped);
    LogBuffer unicode;
    std::string prefix(1023, 'x'); prefix += "\xC3\xBC\n";
    unicode.append(reinterpret_cast<const uint8_t *>(prefix.data()), prefix.size());
    chunk = unicode.read(0);
    assert(chunk.length == 1023 && chunk.next == 1023);
    chunk = unicode.read(chunk.next);
    assert(std::string(chunk.text, chunk.length) == "\xC3\xBC\n");
    puts("Log ring: overwrite, pagination, cursor recovery, empty reads and UTF-8 boundaries passed.");
}
