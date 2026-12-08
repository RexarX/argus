#pragma once

#pragma push_macro("CHAR_MIN")
#pragma push_macro("CHAR_MAX")
#pragma push_macro("SSIZE_MIN")
#pragma push_macro("SSIZE_MAX")
#undef CHAR_MIN
#undef CHAR_MAX
#undef SSIZE_MIN
#undef SSIZE_MAX

#include <nostd/types.hpp>

#pragma pop_macro("SSIZE_MAX")
#pragma pop_macro("SSIZE_MIN")
#pragma pop_macro("CHAR_MAX")
#pragma pop_macro("CHAR_MIN")
