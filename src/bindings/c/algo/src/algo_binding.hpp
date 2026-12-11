#pragma once

#include <binding.hpp>

#include <argus/bound.h>
#include <argus/coverage.h>
#include <argus/optimize.h>
#include <argus/target.h>
#include <argus/types.h>
#include <argus/bound.hpp>
#include <argus/coverage.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/optimize.hpp>
#include <argus/target.hpp>
#ifdef ARGUS_ENABLE_SIM
#include <argus/placement.h>
#include <argus/placement.hpp>
#endif

#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>

namespace argus::binding {

inline Bound from_c(Argus_Bound value) noexcept {
    return {value.min, value.max};
}

inline Target from_c(Argus_Target value) noexcept {
    return {value.min,
            value.max,
            value.index,
            static_cast<Subject>(value.subject),
            static_cast<Variable>(value.variable),
            value.bounded};
}

template <typename T, typename In>
Argus_Status convert(nostd::Arena* arena, const In* source, usize count,
                     nostd::Slice<T>* out) noexcept {
    if (!valid_span(source, count)) return invalid("Missing input array!");
    if (!make_slice(arena, count, out)) return out_of_memory();
    for (usize i = 0; i < count; ++i) {
        (*out)[i] = from_c(source[i]);
    }
    return ARGUS_OK;
}

Error callback_error(Argus_Status value, const char* message) noexcept;

Error dispatch_search(void* user, usize count, Search_Job job,
                      void* context) noexcept;
Argus_Status search_options(const Argus_Search_Options* input,
                            Search_Options* out) noexcept;

void copy_devices(Argus_Lidar* lidars, nostd::Slice<const Lidar> lidar_values,
                  Argus_Mirror* mirrors,
                  nostd::Slice<const Mirror> mirror_values) noexcept;
Argus_Status copy_device_views(nostd::Arena* arena,
                               nostd::Slice<const Lidar> lidars,
                               nostd::Slice<Argus_Lidar>* out) noexcept;

Argus_Status make_terms(nostd::Arena* arena, const Argus_Term* terms,
                        usize count, nostd::Slice<Term>* out, usize lidars,
                        usize scratch) noexcept;
Argus_Status take_metric_failure(nostd::Slice<const Term> terms,
                                 Argus_Status fallback) noexcept;

#ifdef ARGUS_ENABLE_SIM

struct Constraint_Context {
    Argus_Placement_Constraint callback;
    void* user = nullptr;
};

auto placement_constraint(const Placement_Poses& poses, void* opaque) noexcept
    -> Result<bool>;
Argus_Placement_Report to_c(Placement_Report value) noexcept;

#endif

}
