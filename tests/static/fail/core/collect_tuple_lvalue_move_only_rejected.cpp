#include "jh/ranges/collect.h"

#include <memory>
#include <tuple>
#include <vector>

using source_range = std::vector<std::tuple<std::unique_ptr<int>>>;
using target_container = std::vector<std::unique_ptr<int>>;

void collect_move_only_tuple_lvalue(source_range &source) {
    static_cast<void>(jh::ranges::collect_adaptor<target_container>(source));
}
