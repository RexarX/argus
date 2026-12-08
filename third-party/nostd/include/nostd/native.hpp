#pragma once

#include <nostd/platform.hpp>

#if NOSTD_OS_WINDOWS
#include <nostd/windows.hpp>
namespace nostd {
namespace native = windows;
}
#elif NOSTD_OS_LINUX
#include <nostd/linux.hpp>
namespace nostd {
namespace native = linux_os;
}
#elif NOSTD_OS_MACOS
#include <nostd/macos.hpp>
namespace nostd {
namespace native = macos;
}
#else
#error nostd has no platform layer for this operating system
#endif
