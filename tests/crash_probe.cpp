#include "app.h"
#include <iostream>

int wmain(int argc, wchar_t** argv) {
    // Test-only process. The fixture owner creates this marker in its private root.
    if (argc != 2 || !csfix::fs::exists(csfix::Path(argv[1])/L".csfix-crash-test")) return 2;
    try {
        auto plan = csfix::preview(csfix::select_store(argv[1],{}),{});
        csfix::apply(plan, [] { TerminateProcess(GetCurrentProcess(), 86); });
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; }
    return 1;
}
