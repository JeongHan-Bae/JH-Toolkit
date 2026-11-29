# Planned slot lock selection

This page records a future design change. It does not describe the current
`jh::async::slot` API or its present behavior.

The plan is to make the admission lock a type parameter. The default would be
`std::timed_mutex`; callers that require FIFO admission could select
`jh::sync::fifo_timed_mutex`. The selected lock determines the order in which
waiting emitters obtain admission. The default lock does not promise FIFO
ordering, so an emitter can time out while another emitter proceeds.

Events themselves would not enter a resource queue. Emitters wait to acquire
the admission lock, and the operation's timeout still decides whether an event
is accepted. This distinction should be reflected in the API and its tests
when the change is implemented.
