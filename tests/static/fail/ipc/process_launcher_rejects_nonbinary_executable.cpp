#include "jh/synchronous/ipc/process_launcher.h"

using invalid_launcher = jh::sync::ipc::process_launcher<"worker.exe", false>;
static_assert(sizeof(invalid_launcher) > 0);
