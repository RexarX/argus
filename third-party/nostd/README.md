# nostd

A collection of useful functionality for C++ inspired by Jai programming language and it's modules.

## Runtime dependencies

`nostd` is a hosted C++23 library. It uses C99 as the portable baseline andс uses libc, libm, and compiler runtime support where possible.
It uses Win32 APIs on Windows, POSIX and Linux APIs through libc on Linux, and the system `libSystem` on macOS.

The `nostd` target builds without the C++ standard library.
On Linux, linking `nostd::nostd` also links libm for callers of the inline math functions.
