#include <type_traits>
#include "jh/async"
#include "jh/synchronous/fifo_mutex.h"
#include "jh/synchronous/fifo_timed_mutex.h"

static_assert(jh::concepts::timed_excl_lockable<std::timed_mutex>);
static_assert(jh::concepts::timed_excl_lockable<jh::sync::fifo_timed_mutex>);
static_assert(!jh::concepts::timed_excl_lockable<jh::sync::fifo_mutex>);
static_assert(std::is_same_v<decltype(jh::async::slot_hub(std::chrono::milliseconds{1})),
                             jh::async::slot_hub<std::timed_mutex>>);
static_assert(std::is_same_v<decltype(std::declval<jh::async::slot_hub<>>()
                                      .make_listener<int>()), jh::async::listener<int>>);
static_assert(std::is_same_v<decltype(std::declval<jh::async::slot_hub<jh::sync::fifo_timed_mutex>>()
                                      .make_listener<int>()),
                             jh::async::listener<int>>);

static_assert(!std::is_copy_constructible_v<jh::async::slot>);
static_assert(!std::is_copy_assignable_v<jh::async::slot>);
static_assert(std::is_move_constructible_v<jh::async::slot>);
static_assert(std::is_move_assignable_v<jh::async::slot>);
