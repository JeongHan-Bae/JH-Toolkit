#include "jh/macros/type_name.h"

static_assert(jh::macro::type_name<int>() == "int");
