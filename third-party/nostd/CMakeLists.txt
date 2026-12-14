cmake_minimum_required(VERSION 3.21)
project(nostd
    VERSION 0.1.0
    DESCRIPTION "A collection of useful functionality for C++ inspired by Jai programming language and it's modules."
    HOMEPAGE_URL "https://github.com/RexarX/nostd"
    LANGUAGES CXX
)

if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# CMake's MSVC toolchain inserts /EHsc into CMAKE_CXX_FLAGS. This directory
# variable is a copy, so clearing it disables exceptions for nostd targets
# without changing a parent project's flags. /EHs-c- is added per target below.
if(MSVC)
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

get_property(nostd_debug_mode_type CACHE NOSTD_DEBUG_MODE PROPERTY TYPE)
if(nostd_debug_mode_type STREQUAL "BOOL")
  unset(NOSTD_DEBUG_MODE CACHE)
endif()

set(NOSTD_ENABLE_ASSERTIONS "AUTO" CACHE STRING
    "nostd assertions: AUTO for Debug and RelWithDebInfo, ON forces them on, OFF forces them off"
)
set_property(CACHE NOSTD_ENABLE_ASSERTIONS PROPERTY STRINGS AUTO ON OFF)
set_property(CACHE NOSTD_ENABLE_ASSERTIONS PROPERTY HELPSTRING
    "nostd assertions: AUTO for Debug and RelWithDebInfo, ON forces them on, OFF forces them off"
)

set(NOSTD_DEBUG_MODE "AUTO" CACHE STRING
    "nostd debug mode: AUTO for Debug and RelWithDebInfo, ON forces it on, OFF forces it off"
)
set_property(CACHE NOSTD_DEBUG_MODE PROPERTY STRINGS AUTO ON OFF)

option(NOSTD_BUILD_SHARED "Build nostd as a shared library" OFF)
option(NOSTD_BUILD_TESTS "Build nostd tests" ${PROJECT_IS_TOP_LEVEL})

# Dependents include nostd headers into their own translation units. System
# includes keep diagnostics from those headers out of the dependent's build.
# The nostd target itself still includes them normally, so its own build sees them.
if(PROJECT_IS_TOP_LEVEL)
  set(nostd_system_includes_default OFF)
else()
  set(nostd_system_includes_default ON)
endif()
option(NOSTD_SYSTEM_INCLUDES
    "Expose nostd headers as system includes for dependents"
    ${nostd_system_includes_default}
)

set(NOSTD_HEADERS
    include/nostd/detail/format_string.hpp
    include/nostd/detail/hash_slots.hpp
    include/nostd/detail/unicode_case.hpp
    include/nostd/mem/allocator.hpp
    include/nostd/mem/arena.hpp
    include/nostd/mem/bump.hpp
    include/nostd/mem/common.hpp
    include/nostd/mem/aligned_alloc.hpp
    include/nostd/mem/offset.hpp
    include/nostd/mem/temporary_storage.hpp
    include/nostd/mem/virtual_memory.hpp
    include/nostd/mem/flat_pool.hpp
    include/nostd/mem/memory_debugger.hpp
    include/nostd/algorithm.hpp
    include/nostd/any.hpp
    include/nostd/array.hpp
    include/nostd/assert.hpp
    include/nostd/atomic.hpp
    include/nostd/binary_tree.hpp
    include/nostd/bit.hpp
    include/nostd/bit_set.hpp
    include/nostd/chars.hpp
    include/nostd/checked.hpp
    include/nostd/compiler.hpp
    include/nostd/defer.hpp
    include/nostd/dequeue.hpp
    include/nostd/filesystem.hpp
    include/nostd/floats.hpp
    include/nostd/format.hpp
    include/nostd/hash.hpp
    include/nostd/hash_set.hpp
    include/nostd/hash_table.hpp
    include/nostd/heap.hpp
    include/nostd/io.hpp
    include/nostd/thread_pool.hpp
    include/nostd/linked_list.hpp
    include/nostd/linux.hpp
    include/nostd/macos.hpp
    include/nostd/macro.hpp
    include/nostd/math.hpp
    include/nostd/meta.hpp
    include/nostd/native.hpp
    include/nostd/panic.hpp
    include/nostd/parse.hpp
    include/nostd/platform.hpp
    include/nostd/posix.hpp
    include/nostd/print.hpp
    include/nostd/queue.hpp
    include/nostd/random.hpp
    include/nostd/red_black_tree.hpp
    include/nostd/reflection.hpp
    include/nostd/slice.hpp
    include/nostd/sleep.hpp
    include/nostd/sort.hpp
    include/nostd/source_code_location.hpp
    include/nostd/spin_lock.hpp
    include/nostd/stack_trace.hpp
    include/nostd/stack.hpp
    include/nostd/string.hpp
    include/nostd/string_view.hpp
    include/nostd/sync.hpp
    include/nostd/thread.hpp
    include/nostd/time.hpp
    include/nostd/type_info.hpp
    include/nostd/types.hpp
    include/nostd/unicode.hpp
    include/nostd/windows.hpp
)

set(NOSTD_SOURCES
    src/mem/aligned_alloc.cpp
    src/mem/allocator.cpp
    src/mem/arena.cpp
    src/mem/bump.cpp
    src/mem/flat_pool.cpp
    src/mem/memory_debugger.cpp
    src/mem/offset.cpp
    src/mem/temporary_storage.cpp
    src/assert.cpp
    src/filesystem.cpp
    src/format.cpp
    src/thread_pool.cpp
    src/panic.cpp
    src/print.cpp
    src/random.cpp
    src/sleep.cpp
    src/spin_lock.cpp
    src/stack_trace.cpp

)

if(WIN32)
  list(APPEND NOSTD_SOURCES
      src/windows/filesystem.cpp
      src/windows/filesystem.hpp
      src/windows/io.cpp
      src/windows/sleep.cpp
      src/windows/sleep.hpp
      src/windows/stack_trace.cpp
      src/windows/sync.cpp
      src/windows/thread.cpp
      src/windows/time.cpp
      src/windows/virtual_memory.cpp
      src/windows.cpp
      src/windows_api.hpp
  )
else()
  list(APPEND NOSTD_SOURCES
      src/posix/filesystem.cpp
      src/posix/filesystem.hpp
      src/posix/io.cpp
      src/posix/sleep.cpp
      src/posix/sleep.hpp
      src/posix/stack_trace.cpp
      src/posix/sync.cpp
      src/posix/thread.cpp
      src/posix/time.cpp
      src/posix/virtual_memory.cpp
      src/posix.cpp
  )
  if(APPLE)
    list(APPEND NOSTD_SOURCES src/macos.cpp)
  else()
    list(APPEND NOSTD_SOURCES src/linux.cpp)
  endif()
endif()

set(NOSTD_ALL_FILES
    ${NOSTD_HEADERS}
    ${NOSTD_SOURCES}
)

function(nostd_set_config_definition target cache_value macro_name)
  if(cache_value STREQUAL "ON")
    target_compile_definitions(${target} PUBLIC ${macro_name}=1)
  elseif(cache_value STREQUAL "OFF")
    target_compile_definitions(${target} PUBLIC ${macro_name}=0)
  elseif(cache_value STREQUAL "AUTO")
    target_compile_definitions(${target} PUBLIC
        $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:${macro_name}=1>
        $<$<OR:$<CONFIG:Release>,$<CONFIG:MinSizeRel>>:${macro_name}=0>
    )
  else()
    message(FATAL_ERROR "${macro_name} must be AUTO, ON, or OFF (got '${cache_value}')")
  endif()
endfunction()

# libc stays. libstdc++, libc++, and the MSVC C++ standard library do not.
#
# These flags are private. A dependent that uses the C++ standard library
# keeps linking it. nostd_tests stays hosted because tests/format.cpp uses
# <charconv> as an oracle.
function(nostd_disable_cxx_stdlib target)
  if(MSVC)
    # cl.exe records the C++ standard library as /DEFAULTLIB inside each .obj.
    # /Zl omits that record, so linking nostd does not pull libcpmt / msvcprt.
    # A static library has no link step; consumers' own objects already name
    # the C runtime they were compiled with.
    target_compile_options(${target} PRIVATE /Zl)
    if(NOT NOSTD_BUILD_SHARED)
      return()
    endif()

    # /Zl also drops the C runtime directive. A shared library is linked here,
    # so name the C runtime and vcruntime again. libcpmt / msvcprt stay off.
    get_property(runtime TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY)
    if("${runtime}" STREQUAL "")
      set(runtime "${CMAKE_MSVC_RUNTIME_LIBRARY}")
    endif()
    if("${runtime}" STREQUAL "")
      set(runtime "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()

    target_link_libraries(${target} PRIVATE
        "$<$<STREQUAL:${runtime},MultiThreaded>:libcmt.lib;libvcruntime.lib;libucrt.lib>"
        "$<$<STREQUAL:${runtime},MultiThreadedDLL>:msvcrt.lib;vcruntime.lib;ucrt.lib>"
        "$<$<STREQUAL:${runtime},MultiThreadedDebug>:libcmtd.lib;libvcruntimed.lib;libucrtd.lib>"
        "$<$<STREQUAL:${runtime},MultiThreadedDebugDLL>:msvcrtd.lib;vcruntimed.lib;ucrtd.lib>"
    )
    return()
  endif()

  # -nostdinc++: do not search libstdc++ / libc++ headers.
  # -nostdlib++: do not link those libraries. libc and libgcc / compiler-rt stay.
  target_compile_options(${target} PRIVATE -nostdinc++)
  target_link_options(${target} PRIVATE -nostdlib++)
endfunction()

# Flags stay private so they compile nostd without becoming usage requirements.
# Optimization, debug info, and NDEBUG stay on CMake's per-config flag variables.
function(nostd_set_private_compile_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE
        /W4
        /permissive-
        /Zc:preprocessor
        /Zc:__cplusplus
        /utf-8
        /GR-
        /EHs-c-
        /wd4577
    )
  else()
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -fno-exceptions
        -fno-rtti
        $<$<CONFIG:RelWithDebInfo>:-fno-omit-frame-pointer>
    )
  endif()
endfunction()

if(NOSTD_BUILD_SHARED)
  set(NOSTD_LIBRARY_TYPE SHARED)
else()
  set(NOSTD_LIBRARY_TYPE STATIC)
endif()

add_library(nostd ${NOSTD_LIBRARY_TYPE} ${NOSTD_ALL_FILES})
add_library(nostd::nostd ALIAS nostd)
set_target_properties(nostd PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(nostd PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
if(NOSTD_SYSTEM_INCLUDES)
  target_include_directories(nostd SYSTEM INTERFACE
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
  )
else()
  target_include_directories(nostd INTERFACE
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
  )
endif()

target_compile_features(nostd PUBLIC cxx_std_23)
nostd_set_private_compile_options(nostd)
nostd_disable_cxx_stdlib(nostd)
nostd_set_config_definition(nostd "${NOSTD_ENABLE_ASSERTIONS}" NOSTD_ENABLE_ASSERTIONS)
nostd_set_config_definition(nostd "${NOSTD_DEBUG_MODE}" NOSTD_DEBUG_MODE)

if(WIN32)
  target_link_libraries(nostd PUBLIC bcrypt dbghelp)
  if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    # clang-cl can lower the Windows clock's 128-bit division to __udivti3.
    set(clang_builtins_args /clang:-rtlib=compiler-rt /clang:--print-libgcc-file-name)
    if(CMAKE_CXX_COMPILER_TARGET)
      list(PREPEND clang_builtins_args "--target=${CMAKE_CXX_COMPILER_TARGET}")
    endif()
    execute_process(COMMAND "${CMAKE_CXX_COMPILER}" ${clang_builtins_args}
        OUTPUT_VARIABLE clang_builtins OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    if(NOT EXISTS "${clang_builtins}")
      message(FATAL_ERROR "clang-cl compiler runtime not found: ${clang_builtins}")
    endif()
    target_link_libraries(nostd PRIVATE "${clang_builtins}")
  endif()
else()
  set(THREADS_PREFER_PTHREAD_FLAG TRUE)
  find_package(Threads REQUIRED)
  target_link_libraries(nostd PUBLIC Threads::Threads)
  target_link_libraries(nostd PUBLIC ${CMAKE_DL_LIBS})
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Inline math functions can call libm in the consumer.
    target_link_libraries(nostd PUBLIC m)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # linux.hpp exposes struct stat, so consumers must use the same libc ABI.
    target_compile_definitions(nostd PUBLIC _FILE_OFFSET_BITS=64 _TIME_BITS=64)

    include(CheckCXXSourceCompiles)
    include(CMakePushCheckState)
    function(nostd_link_atomic_runtime target)
      cmake_push_check_state(RESET)
      set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
      set(probe [=[
        bool update(unsigned long long *value, unsigned long long *expected) {
          __atomic_store_n(value, 1, __ATOMIC_RELEASE);
          const auto old = __atomic_load_n(value, __ATOMIC_ACQUIRE);
          const auto next = __atomic_exchange_n(value, old, __ATOMIC_SEQ_CST);
          __atomic_fetch_add(value, next, __ATOMIC_RELAXED);
          return __atomic_compare_exchange_n(
              value, expected, next, false, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
        }
        int main() {
          unsigned long long value = 0, expected = 1;
          return update(&value, &expected);
        }
      ]=])
      check_cxx_source_compiles("${probe}" NOSTD_ATOMICS_LINK_WITHOUT_RUNTIME)
      if(NOT NOSTD_ATOMICS_LINK_WITHOUT_RUNTIME)
        set(CMAKE_REQUIRED_LIBRARIES atomic)
        check_cxx_source_compiles("${probe}" NOSTD_ATOMICS_LINK_WITH_LIBATOMIC)
        if(NOT NOSTD_ATOMICS_LINK_WITH_LIBATOMIC)
          message(FATAL_ERROR "nostd requires a working atomic runtime for this target.")
        endif()
        # Atomic operations are inline and compiled by consumers.
        target_link_libraries(${target} PUBLIC atomic)
      endif()
      cmake_pop_check_state()
    endfunction()
    nostd_link_atomic_runtime(nostd)
  endif()
endif()

if(NOSTD_BUILD_SHARED)
  # Dependents and the library both see NOSTD_BUILD_SHARED.
  # Only this target sees NOSTD_BUILDING, so NOSTD_API dllexports here and
  # dllimports everywhere else.
  target_compile_definitions(nostd
      PUBLIC NOSTD_BUILD_SHARED=1
      PRIVATE NOSTD_BUILDING=1
  )
  # GCC, Clang, and AppleClang hide everything NOSTD_API does not mark.
  # Windows exports through __declspec on NOSTD_API instead.
  set_target_properties(nostd PROPERTIES
      CXX_VISIBILITY_PRESET hidden
      VISIBILITY_INLINES_HIDDEN ON
  )
endif()

if(NOSTD_BUILD_TESTS)
  enable_testing()

  set(NOSTD_TESTS
      tests/algorithm.cpp
      tests/any.cpp
      tests/array.cpp
      tests/atomic.cpp
      tests/assert.cpp
      tests/binary_tree.cpp
      tests/bit.cpp
      tests/bit_set.cpp
      tests/chars.cpp
      tests/check.hpp
      tests/checked.cpp
      tests/defer.cpp
      tests/filesystem.cpp
      tests/dequeue.cpp
      tests/format.cpp
      tests/hash.cpp
      tests/hash_set.cpp
      tests/hash_table.cpp
      tests/heap.cpp
      tests/io.cpp
      tests/thread_pool.cpp
      tests/linked_list.cpp
      tests/main.cpp
      tests/math.cpp
      tests/mem/aligned_alloc.cpp
      tests/mem/allocator.cpp
      tests/mem/arena.cpp
      tests/mem/bump.cpp
      tests/mem/common.cpp
      tests/mem/flat_pool.cpp
      tests/mem/memory_debugger.cpp
      tests/mem/offset.cpp
      tests/mem/virtual_memory.cpp
      tests/mem/temporary_storage.cpp
      tests/meta.cpp
      tests/panic.cpp
      tests/parse.cpp
      tests/posix.cpp
      tests/print.cpp
      tests/queue.cpp
      tests/random.cpp
      tests/red_black_tree.cpp
      tests/slice.cpp
      tests/sleep.cpp
      tests/sort.cpp
      tests/source_code_location.cpp
      tests/spin_lock.cpp
      tests/stack_trace.cpp
      tests/stack.cpp
      tests/string.cpp
      tests/string_view.cpp
      tests/sync.cpp
      tests/thread.cpp
      tests/time.cpp
      tests/type_info.cpp
      tests/types.cpp
      tests/unicode.cpp
      tests/windows.cpp
  )

  add_executable(nostd_tests ${NOSTD_TESTS})
  target_link_libraries(nostd_tests PRIVATE nostd::nostd)
  nostd_set_private_compile_options(nostd_tests)
  add_test(NAME nostd_tests COMMAND nostd_tests)
  set_tests_properties(nostd_tests PROPERTIES TIMEOUT 120)

  source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${NOSTD_ALL_FILES} ${NOSTD_TESTS})
endif()
