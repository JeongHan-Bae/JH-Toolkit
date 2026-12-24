#include "jh/concurrent/occ_box.h"

#include <memory>
#include <tuple>

struct value_update {
    void operator()(int &) const;
};

struct pointer_update {
    std::shared_ptr<int> operator()(const std::shared_ptr<int> &) const;
};

void apply_mixed_operations(jh::conc::occ_box<int, true> &first,
                            jh::conc::occ_box<int, true> &second) {
    (void) jh::conc::apply_to(std::tie(first, second),
                              std::tuple{value_update{}, pointer_update{}});
}
