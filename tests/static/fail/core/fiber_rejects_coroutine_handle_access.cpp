#include "jh/asynchronous/fiber.h"

void access_fiber_handle(jh::async::fiber &value) {
    (void) value.co_ro;
}
