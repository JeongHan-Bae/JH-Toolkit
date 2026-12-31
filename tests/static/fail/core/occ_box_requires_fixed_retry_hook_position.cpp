#include "jh/concurrent/occ_box.h"

void rejected_legacy_business_argument() {
    jh::conc::occ_box<int> box(0);
    int amount = 2;
    box.write([](int &value, int &delta) { value += delta; }, amount);
}
