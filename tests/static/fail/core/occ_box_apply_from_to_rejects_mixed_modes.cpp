#include "jh/concurrent/occ_box.h"

#include <memory>
#include <tuple>

void rejected(jh::conc::occ_box<int> &first, jh::conc::occ_box<int> &second) {
    (void) jh::conc::apply_from_to(std::tie(first), std::tie(first, second),
        [](const int &value) {
            return std::tuple{value + 1, std::make_shared<const int>(value - 1)};
        });
}
