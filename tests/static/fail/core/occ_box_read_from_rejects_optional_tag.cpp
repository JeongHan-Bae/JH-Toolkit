#include "jh/concurrent/occ_box.h"

#include <optional>
#include <tuple>

void rejected(jh::conc::occ_box<int> &box) {
    (void) jh::conc::read_from(std::tie(box),
        [](const int &) { return std::nullopt; });
}
