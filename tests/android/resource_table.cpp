#include "../../engine/libs/DynRes/dynres.h"
#include <dlfcn.h>
#include <cassert>
#include <cstring>
#include <cstdio>
int main(int argc, char** argv) {
    assert(argc == 2);
    void* module = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!module) { std::fprintf(stderr, "%s\n", dlerror()); return 1; }
    char text[128]{};
    assert(LoadString(module, 579, text, sizeof(text)) > 0); // IDS_SINGLEPLAYER
    assert(std::strcmp(text, "Single player") == 0);
    std::puts("Embedded web resource table: Single player");
    dlclose(module);
}
