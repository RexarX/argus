#include <argus/allocator.h>

#include <argus/argus.h>

#include <stdbool.h>
#include <stdio.h>

#if defined(ARGUS_ENABLE_SIM) && defined(ARGUS_ENABLE_EMBREE_BACKEND)
static Argus_Status scan_scene(void) {
    const Argus_Float3 vertices[] = {
        {-2.0f, -2.0f, 4.0f}, {0.0f, 2.0f, 4.0f}, {2.0f, -2.0f, 4.0f}};
    const Argus_Uint3 triangles[]   = {{0u, 1u, 2u}};
    const Argus_Mesh_View mesh      = {vertices, 3u, triangles, 1u};
    const Argus_Float3 directions[] = {{0.0f, 0.0f, 1.0f}};
    const Argus_Lidar lidar         = {.directions      = directions,
                                       .direction_count = 1u,
                                       .scale           = 1.0f,
                                       .distance        = 10.0f};

    Argus_Instance* instance = NULL;
    Argus_Scene* scene       = NULL;
    Argus_Status result =
        argus_sim_create_instance_for(ARGUS_BACKEND_EMBREE, &instance);
    if (result == ARGUS_OK) {
        result = argus_sim_create_scene(instance, mesh, &scene);
    }
    Argus_Hit hit = {0};
    if (result == ARGUS_OK) {
        result = argus_sim_cast(scene, &lidar, 1u, NULL, 0u, 0u, &hit, 1u, NULL,
                                NULL);
    }
    if (result == ARGUS_OK) {
        printf("Scan hit: %d, distance: %.3f m\n", hit.hit, hit.distance);
    }

#ifdef ARGUS_ENABLE_ALGO
    Argus_Surface* surface = NULL;
    const Argus_Grid grid  = {{-4.0f, -4.0f, 0.0f}, 8.0f, {1u, 1u, 1u}};
    if (result == ARGUS_OK) {
        result = argus_surface_voxels(mesh, grid, &surface);
    }
    if (result == ARGUS_OK) {
        const uint32_t* voxels = NULL;
        const float* area      = NULL;
        const size_t count  = argus_get_surface(surface, &voxels, &area);
        const uint8_t group = 0u;
        const float weight  = 1.0f;
        const Argus_Coverage config = {.grid          = grid,
                                       .targets       = voxels,
                                       .target_count  = count,
                                       .area          = area,
                                       .area_count    = count,
                                       .groups        = &group,
                                       .group_count   = 1u,
                                       .group_weights = &weight,
                                       .weight_count  = 1u};
        const Argus_Term term       = {
            .metric = ARGUS_COVERAGE, .coverage = &config, .weight = 1.0f};
        uint64_t mask         = 0u;
        const Argus_Eval eval = {&lidar, 1u, &hit, 1u, surface, &mask, 1u};
        float score           = 0.0f;
        result                = argus_score(&term, 1u, &eval, &score);
        if (result == ARGUS_OK) printf("Coverage: %.3f\n", score);
    }
    argus_destroy_surface(surface);
#endif
    argus_sim_destroy_scene(scene);
    argus_sim_destroy_instance(instance);
    return result;
}
#endif

#ifdef ARGUS_ENABLE_ALGO
static Argus_Status objective(void* user, const float* params, size_t count,
                              Argus_Candidate_Score* out) {
    (void)user;
    if (count != 1u) return ARGUS_INVALID;
    const float offset = params[0] - 3.0f;
    *out =
        (Argus_Candidate_Score){.value = -(offset * offset), .feasible = true};
    return ARGUS_OK;
}
#endif

int main(void) {
    const ArgusVersion header = argus_header_version();
    const ArgusVersion linked = argus_linked_version();
    const bool compatible     = argus_compatible_with_headers();
    printf("argus headers %u.%u.%u\n", header.major, header.minor,
           header.patch);
    printf("argus linked %u.%u.%u (%s) compatible=%d\n", linked.major,
           linked.minor, linked.patch, argus_version_string(),
           compatible ? 1 : 0);
    if (!compatible) return 1;

    const Argus_Allocator heap = argus_get_heap_allocator();
    void* memory               = NULL;
    Argus_Status result        = argus_allocator_allocate(
        heap, sizeof(float), ARGUS_ALLOCATOR_DEFAULT_ALIGNMENT, &memory);
    if (result != ARGUS_OK) {
        fprintf(stderr, "%s\n", argus_last_error_message());
        return 1;
    }
#if defined(ARGUS_ENABLE_SIM) && defined(ARGUS_ENABLE_EMBREE_BACKEND)
    result = scan_scene();
#endif
#ifdef ARGUS_ENABLE_ALGO
    if (result == ARGUS_OK) {
        const Argus_Bound bound      = {0.0f, 10.0f};
        Argus_Search_Options options = argus_search_options();
        options.seed                 = 7u;
        float* param                 = memory;
        *param                       = 5.0f;
        float score                  = 0.0f;
        result = argus_optimize(&bound, 1u, objective, NULL, param,
                                     &options, &score);
        if (result == ARGUS_OK)
            printf("Best parameter: %.3f, score: %.3f\n", *param, score);
    }
#endif
    argus_allocator_free(heap, memory);
    if (result != ARGUS_OK) fprintf(stderr, "%s\n", argus_last_error_message());
    return result == ARGUS_OK ? 0 : 1;
}
