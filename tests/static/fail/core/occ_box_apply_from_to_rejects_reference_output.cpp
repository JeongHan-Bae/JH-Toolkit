#include "jh/concurrent/occ_box.h"

#include <tuple>

void rejected(jh::conc::occ_box<int> &box) {
    (void) jh::conc::apply_from_to(std::tie(box), std::tie(box),
        [](const int &value) { return std::tie(value); });
}
