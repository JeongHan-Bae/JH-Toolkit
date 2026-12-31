#include "jh/concurrent/occ_box.h"

void rejected_nonvoid_hook() {
    jh::conc::occ_box<int> box(0);
    box.write([](int &value) { ++value; }, [] { return 1; });
}
