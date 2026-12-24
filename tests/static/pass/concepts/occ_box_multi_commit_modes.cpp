#include "jh/concurrent/occ_box.h"

#include <memory>
#include <tuple>
#include <type_traits>

struct value_update {
    void operator()(int &) const;
};

struct pointer_update {
    std::shared_ptr<int> operator()(const std::shared_ptr<int> &) const;
};

template<typename Box>
concept accepts_value_apply = requires(Box &first, Box &second) {
    jh::conc::apply_to(std::tie(first, second), std::tuple{value_update{}, value_update{}});
};

template<typename Box>
concept accepts_pointer_apply = requires(Box &first, Box &second) {
    jh::conc::apply_to(std::tie(first, second), std::tuple{pointer_update{}, pointer_update{}});
};

using multi_commit_box = jh::conc::occ_box<int, true>;
using single_commit_box = jh::conc::occ_box<int, false>;

static_assert(!std::same_as<multi_commit_box, single_commit_box>);
static_assert(multi_commit_box::multi_commit_enabled);
static_assert(!single_commit_box::multi_commit_enabled);
static_assert(accepts_value_apply<multi_commit_box>);
static_assert(accepts_pointer_apply<multi_commit_box>);
static_assert(!accepts_value_apply<single_commit_box>);

bool instantiate_multi_commit_apply(multi_commit_box &first, multi_commit_box &second) {
    return jh::conc::apply_to(std::tie(first, second),
                              std::tuple{value_update{}, value_update{}});
}
