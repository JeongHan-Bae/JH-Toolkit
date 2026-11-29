# Slot lock selection

This plan is implemented in `jh::async::slot_hub<Mutex>`. See the
[slot reference](slot.md) for the current API and examples.

The admission lock is a type parameter. The default is
`std::timed_mutex`; callers that require FIFO admission can select
`jh::sync::fifo_timed_mutex`. The selected lock determines the order in which
waiting emitters obtain admission. The default lock does not promise FIFO
ordering, so an emitter can time out while another emitter proceeds.

Events themselves do not enter a resource queue. Emitters wait to acquire
the admission lock, and the operation's timeout still decides whether an event
is accepted. The API and tests reflect this distinction.
