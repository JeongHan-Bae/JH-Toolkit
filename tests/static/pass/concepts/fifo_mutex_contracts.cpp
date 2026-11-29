#include "jh/sync"
#include "jh/conceptual/mutex_like.h"
#include <type_traits>
#include <concepts>
#include <cstddef>

static_assert(requires(const jh::sync::fifo_mutex &m) {
    { m.waiting_count() } -> std::same_as<std::size_t>;
});
static_assert(requires(const jh::sync::fifo_timed_mutex &m) {
    { m.waiting_count() } -> std::same_as<std::size_t>;
});

static_assert(jh::concepts::basic_lockable<jh::sync::fifo_mutex>);
static_assert(jh::concepts::excl_lockable<jh::sync::fifo_mutex>);
static_assert(jh::concepts::mutex_like<jh::sync::fifo_mutex>);
static_assert(!jh::concepts::timed_excl_lockable<jh::sync::fifo_mutex>);
static_assert(jh::concepts::timed_excl_lockable<jh::sync::fifo_timed_mutex>);
static_assert(jh::concepts::timed_mutex_like<jh::sync::fifo_timed_mutex>);
static_assert(!std::is_copy_constructible_v<jh::sync::fifo_admission>);
static_assert(!std::is_move_constructible_v<jh::sync::fifo_admission>);
static_assert(!std::is_copy_constructible_v<jh::sync::fifo_admission::guard_type>);
static_assert(!std::is_move_constructible_v<jh::sync::fifo_admission::guard_type>);
static_assert(!std::is_copy_constructible_v<jh::sync::fifo_mutex>);
static_assert(!std::is_move_constructible_v<jh::sync::fifo_mutex>);
static_assert(!std::is_copy_constructible_v<jh::sync::fifo_timed_mutex>);
static_assert(!std::is_move_constructible_v<jh::sync::fifo_timed_mutex>);
