#ifndef ARGUS_COMPILER_H
#define ARGUS_COMPILER_H

#if defined(__GNUC__) || defined(__clang__)
#define ARGUS_C_PRINTF(fmt_index, args_index) \
    __attribute__((format(printf, fmt_index, args_index)))
#else
#define ARGUS_C_PRINTF(fmt_index, args_index)
#endif

#endif
