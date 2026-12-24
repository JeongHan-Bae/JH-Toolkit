#include "jh/asynchronous/generator.h"

void access_generator_handle(jh::async::generator<int> &value) {
    (void) value.co_ro;
}
