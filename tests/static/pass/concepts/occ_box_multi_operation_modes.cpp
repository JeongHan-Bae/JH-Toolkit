#include "jh/concurrent/occ_box.h"

#include <memory>
#include <tuple>
#include <type_traits>

struct value_update {
    void operator()(int &) const;
};

struct pointer_update {
    std::shared_ptr<int> operator()(const std::shared_ptr<const int> &) const;
};

struct retry_hook {
    void operator()() &;
};

struct value_update_with_arg {
    void operator()(int &, int &) &;
};

struct invalid_retry_hook {
    int operator()() &;
};

template<typename Box>
concept accepts_value_apply = requires(Box &first, Box &second) {
    jh::conc::apply_to(std::tie(first, second), std::tuple{value_update{}, value_update{}});
};

template<typename Box>
concept accepts_pointer_apply = requires(Box &first, Box &second) {
    jh::conc::apply_to(std::tie(first, second), std::tuple{pointer_update{}, pointer_update{}});
};

using multi_operation_box = jh::conc::occ_box<int, true>;
using single_operation_box = jh::conc::occ_box<int, false>;

static_assert(!std::same_as<multi_operation_box, single_operation_box>);
static_assert(!std::is_nothrow_copy_assignable_v<multi_operation_box>);
static_assert(!std::is_nothrow_move_assignable_v<multi_operation_box>);
static_assert(multi_operation_box::multi_operation_enabled);
static_assert(!single_operation_box::multi_operation_enabled);
static_assert(accepts_value_apply<multi_operation_box>);
static_assert(accepts_pointer_apply<multi_operation_box>);
static_assert(!accepts_value_apply<single_operation_box>);
static_assert(jh::conc::detail::valid_retry_hook<std::nullptr_t>);
static_assert(jh::conc::detail::valid_retry_hook<retry_hook>);
static_assert(!jh::conc::detail::valid_retry_hook<invalid_retry_hook>);
static_assert(requires(multi_operation_box &box, int &value, retry_hook &hook) {
    box.write(value_update_with_arg{}, hook, value);
    box.try_write(value_update_with_arg{}, 2, hook, value);
});

bool instantiate_multi_operation_apply(multi_operation_box &first, multi_operation_box &second) {
    return jh::conc::apply_to(std::tie(first, second),
                              std::tuple{value_update{}, value_update{}});
}
