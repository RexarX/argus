#pragma once

#include <nostd/time.hpp>

namespace nostd::posix {

void sleep_span(Duration duration) noexcept;

} // namespace nostd::posix

#if NOSTD_OS_LINUX
namespace nostd::linux_os {
using posix::sleep_span;
} // namespace nostd::linux_os
#elif NOSTD_OS_MACOS
namespace nostd::macos {
using posix::sleep_span;
} // namespace nostd::macos
#endif
