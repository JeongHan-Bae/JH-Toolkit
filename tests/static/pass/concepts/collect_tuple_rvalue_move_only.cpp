#include "jh/ranges/collect.h"

#include <memory>
#include <tuple>
#include <type_traits>
#include <vector>

using source_range = std::vector<std::tuple<std::unique_ptr<int>>>;
using target_container = std::vector<std::unique_ptr<int>>;

static_assert(jh::concepts::collectable_container_for<target_container, source_range>);

target_container collect_move_only_tuple_rvalue() {
    source_range source;
    source.emplace_back(std::make_unique<int>(42));
    return jh::ranges::collect_adaptor<target_container>(std::move(source));
}
