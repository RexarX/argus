find_package(doctest 2.4.11 CONFIG QUIET)
if(NOT TARGET doctest::doctest)
  CPMAddPackage(
      NAME doctest
      VERSION 2.4.11
      URL https://codeload.github.com/doctest/doctest/zip/refs/tags/v2.4.11
      URL_HASH SHA256=6745e17682d6e2be1ea31ec8bf1814a3d7cb17d61d120e5f2ee5a075926634ad
      OPTIONS "DOCTEST_WITH_TESTS OFF" "DOCTEST_NO_INSTALL ON"
  )
endif()

add_executable(argus_tests main.cpp)
target_link_libraries(argus_tests PRIVATE argus::argus doctest::doctest)
argus_apply_conventions(argus_tests ALLOW_EXCEPTIONS)
if(MSVC)
  target_compile_options(argus_tests PRIVATE /EHsc)
endif()

if(ARGUS_ENABLE_EMBREE_BACKEND AND ARGUS_BUILD_SIM)
  argus_target_copy_embree_runtime(argus_tests)
endif()

argus_target_copy_windows_runtime(argus_tests)
add_test(NAME argus_tests COMMAND argus_tests)
