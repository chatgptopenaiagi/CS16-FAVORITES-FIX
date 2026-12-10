#include "favorites.h"
#include <cstring>
#include <vector>

// Use the public header and the import library exactly as a native caller would.
int main() {
    const char vdf[] = "\"filters\" { \"history\" {} \"favorites\" {} }";
    unsigned size = 0, favorites = 0, history = 0;
    if (cs16_abi_version() != 1) return 1;
    if (cs16_merge(vdf, sizeof(vdf)-1, nullptr, 0, nullptr, 0, &size, &favorites, &history)) return 2;
    std::vector<char> bytes(size);
    if (cs16_merge(vdf, sizeof(vdf)-1, nullptr, 0, bytes.data(), size, &size, &favorites, &history)) return 3;
    const char expected[] = "\"filters\"\r\n{\r\n\t\"favorites\"\r\n\t{\r\n\t}\r\n\r\n\t\"history\"\r\n\t{\r\n\t}\r\n\r\n}\r\n";
    return favorites != 0 || history != 0 || size != sizeof(expected)-1 ||
           std::memcmp(bytes.data(), expected, size) != 0;
}
