#include "jh/concurrent/occ_box.h"

#include <tuple>

void rejected(jh::conc::occ_box<int> &box) {
    (void) jh::conc::read_from(std::tie(box),
        [](const int &value) -> const int & { return value; });
}
