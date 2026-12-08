#pragma once

#define NOSTD_STRINGIFY_IMPL(x) #x
#define NOSTD_STRINGIFY(x) NOSTD_STRINGIFY_IMPL(x)

#define NOSTD_CONCAT_IMPL(a, b) a##b
#define NOSTD_CONCAT(a, b) NOSTD_CONCAT_IMPL(a, b)

#define NOSTD_ANONYMOUS_VAR(prefix) NOSTD_CONCAT(prefix, __LINE__)

// __COUNTER__ so one macro can mint several names that refer to each other.
#define NOSTD_ANONYMOUS_ID(prefix) NOSTD_CONCAT(prefix, __COUNTER__)
