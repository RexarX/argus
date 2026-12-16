#pragma once

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/optimize.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/math.hpp>
#include <nostd/thread_pool.hpp>
#include <nostd/types.hpp>

namespace argus::detail {

struct Search_Work {
    Search_Job job;
    void* context = nullptr;
    usize index   = 0;
};

struct Search_Pool {
    u32 workers      = 1;
    bool initialized = false;
    nostd::Thread_Pool pool;
    nostd::Array<Search_Work> jobs = {.allocator = MIMALLOC_ALLOCATOR};
};

[[nodiscard]] constexpr usize get_search_batch_width(
    usize batch_size, usize evaluations) noexcept {
    return evaluations > 1 ? nostd::min(batch_size, evaluations - 1) : 1;
}

[[nodiscard]] constexpr u32 get_search_worker_count(usize requested,
                                                    usize width,
                                                    u32 cores) noexcept {
    const auto limit =
        requested == 0
            ? static_cast<usize>(nostd::min(4u, nostd::max(cores, 1u)))
            : requested;
    return static_cast<u32>(nostd::min(nostd::min(limit, width),
                                       static_cast<usize>(nostd::S32_MAX - 1)));
}

inline void destroy(Search_Pool* pool) noexcept {
    if (pool->initialized) nostd::destroy(&pool->pool);
    pool->initialized = false;
    nostd::destroy(&pool->jobs);
    pool->jobs.allocator = MIMALLOC_ALLOCATOR;
}

inline Error dispatch_pool(void* user, usize count, Search_Job job,
                           void* context) noexcept {
    auto& pool = *static_cast<Search_Pool*>(user);
    if (pool.workers <= 1) {
        for (usize index = 0; index < count; ++index) {
            job(context, index);
        }
        return Error::NONE;
    }
    if (!pool.initialized) {
        if (!nostd::init(&pool.pool, pool.workers)) {
            return Error::OUT_OF_MEMORY;
        }
        pool.initialized = true;
    }

    if (!try_resize(&pool.jobs, count)) return Error::OUT_OF_MEMORY;
    usize index = 0;
    for (; index < count; ++index) {
        auto* work = &pool.jobs[index];
        *work      = {.job = job, .context = context, .index = index};
        if (!nostd::submit_untracked(
                &pool.pool, {.proc =
                                 [](void* data) noexcept {
                                     const auto& item =
                                         *static_cast<const Search_Work*>(data);
                                     item.job(item.context, item.index);
                                 },
                             .data = work})) {
            break;
        }
    }
    nostd::wait_for_idle(&pool.pool);
    return index == count ? Error::NONE : Error::OUT_OF_MEMORY;
}

inline void use_search_pool(Search_Options* options, Search_Pool* pool,
                            usize batch_width) noexcept {
    if (options->dispatch != nullptr) return;
    if (batch_width > 1 && options->worker_count != 1) {
        const auto cores =
            options->worker_count == 0 ? nostd::get_core_count() : 0u;
        pool->workers =
            get_search_worker_count(options->worker_count, batch_width, cores);
    }
    options->dispatch      = dispatch_pool;
    options->dispatch_user = pool;
}

}
