#define JH_INTERPROCESS_ALLOW_PARENT_PATH 1

#include "jh/synchronous/ipc/ipc_limits.h"

static_assert(jh::sync::ipc::limits::valid_relative_path<"../worker">());
static_assert(jh::sync::ipc::limits::valid_relative_path<"./worker">());
static_assert(jh::sync::ipc::limits::valid_relative_path<"a/./worker">());
static_assert(jh::sync::ipc::limits::valid_relative_path<"a/.">());
