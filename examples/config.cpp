#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/mirror_config.hpp>
#include <argus/types.hpp>

#include <nostd/defer.hpp>
#include <nostd/print.hpp>
#include <nostd/slice.hpp>

namespace {

using namespace argus;

int show_configs(const Lidar_Config& lidar, const Mirror_Config& mirror,
                 nostd::Slice<const char*> args) {
    auto pattern = create_ray_pattern(lidar.pattern);
    if (!is_success(pattern)) return 1;
    defer {
        destroy(&pattern.value);
    };

    nostd::println("LiDAR range % m, % rays", lidar.range,
                   pattern.value.directions.size);
    nostd::println("Mirror width % m, height % m", mirror.mirror_size.width,
                   mirror.mirror_size.height);

    if (lidar.display.path.size != 0) {
        auto mesh = import_mesh(lidar.display.path.data);
        if (!is_success(mesh)) return 1;
        defer {
            destroy(&mesh.value);
        };

        const auto triangles = mesh.value.triangles.size;
        if (triangles == 0) {
            nostd::println("LiDAR display mesh has no triangles!");
            return 1;
        }
        nostd::println("LiDAR display mesh has % triangles", triangles);
    }

    if (args.size == 5 && (!is_success(save_lidar_config(lidar, args[3])) ||
                           !is_success(save_mirror_config(mirror, args[4])))) {
        return 1;
    }
    return 0;
}

}

int main(int argc, const char* argv[]) {
    if (argc != 3 && argc != 5) {
        nostd::println(
            "usage: config_example <lidar.json> <mirror.json> "
            "[<lidar-out.json> <mirror-out.json>]");
        return 1;
    }

    auto lidar = argus::load_lidar_config(argv[1]);
    if (!argus::is_success(lidar)) return 1;
    defer {
        argus::destroy(&lidar.value);
    };

    auto mirror      = argus::load_mirror_config(argv[2]);
    const int status = argus::is_success(mirror)
                           ? show_configs(lidar.value, mirror.value,
                                          nostd::create_slice(argv, argc))
                           : 1;
    if (argus::is_success(mirror)) argus::destroy(&mirror.value);
    return status;
}
