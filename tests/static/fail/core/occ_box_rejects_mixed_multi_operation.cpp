#include "jh/concurrent/occ_box.h"

#include <tuple>

struct increment {
    void operator()(int &) const;
};

void apply_mixed_modes(jh::conc::occ_box<int, true> &multi,
                       jh::conc::occ_box<int, false> &single) {
    (void) jh::conc::apply_to(std::tie(multi, single), std::tuple{increment{}, increment{}});
}
