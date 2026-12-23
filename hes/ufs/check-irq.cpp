#include "fault.h"
#include <cstdio>
int main() {
    unsigned kind, number, flags;
    for (unsigned i = 0; i <= 81; i++) {
        if (std::scanf("%u%u%u", &kind, &number, &flags) != 3 || kind || flags != 4 ||
            (i && number + 32 != hesufs::faultIntid(i - 1)))
            return 1;
    }
    std::puts("live.dtb: 81 context INTIDs and trigger types verified");
}
