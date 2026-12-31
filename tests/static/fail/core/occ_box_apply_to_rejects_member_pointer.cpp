#include "jh/concurrent/occ_box.h"

#include <tuple>

struct value {
    int number;
    void advance();
};

void rejected(jh::conc::occ_box<value> &box) {
    (void) jh::conc::apply_to(std::tie(box), std::tuple{&value::advance});
}
