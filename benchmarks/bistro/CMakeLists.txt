if(NOT (ARGUS_BUILD_SIM AND ARGUS_BUILD_ALGO AND ARGUS_BUILD_COMMON AND
        ARGUS_ENABLE_EMBREE_BACKEND))
  message(FATAL_ERROR "The Bistro benchmark requires Argus sim, algo, common, and Embree!")
endif()

argus_add_benchmark(NAME bistro SOURCES bistro.cpp)
