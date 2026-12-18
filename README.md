<a id="readme-top"></a>

<!-- PROJECT SHIELDS -->

[![C++23][cpp-shield]][cpp-url]
[![MIT License][license-shield]][license-url]

<!-- PROJECT LOGO -->

<br />

<div align="center">

# argus

LiDAR and mirror parameter optimization

<b><a href="#getting-started">Get Started »</a></b> · <a href="#key-features">Features</a> · <a href="#modules">Modules</a> · <a href="#building">Build</a> · <a href="#using-as-a-dependency">Third-Party</a> · <a href="#documentation">Docs</a>

</div>

---

## Table of Contents

- <a href="#about-the-project">About The Project</a>
  - <a href="#key-features">Key Features</a>
  - <a href="#design-philosophy">Design Philosophy</a>
- <a href="#modules">Modules</a>
- <a href="#getting-started">Getting Started</a>
  - <a href="#requirements">Requirements</a>
  - <a href="#installing-dependencies">Installing Dependencies</a>
  - <a href="#building">Building</a>
  - <a href="#run-the-example">Run the Example</a>
- <a href="#using-as-a-dependency">Using as a Dependency</a>
  - <a href="#method-1-add_subdirectory">add_subdirectory</a>
  - <a href="#method-2-fetchcontent">FetchContent</a>
  - <a href="#method-3-cpm">CPM</a>
  - <a href="#method-4-installed-package-find_package">Installed Package (find_package)</a>
- <a href="#documentation">Documentation</a>
- <a href="#development">Development</a>
- <a href="#license">License</a>
- <a href="#contact">Contact</a>

---

## About The Project

**argus** takes LiDAR parameters (viewing angle, range, scanning pattern) and a target scene, looks for blind spots, and searches for a mirror pose that covers them. Intersection runs through a ray-tracing backend. The first backend is CPU [Embree](https://github.com/RenderKit/embree).

<a href="#readme-top">↑ Back to Top</a>

### Key Features

- **Constrained 3D optimization** - seeded differential evolution for LiDAR and mirror placement, including mesh surface mounts and collision geometry
- **Embree on CPU** - `ARGUS_ENABLE_EMBREE_BACKEND` fetches Embree 4.4.1 binaries at configure time
- **C and Python bindings** - C API plus pybind11 3.x modules
- **Modular build** - enable algorithm, simulation, gui and bindings independently
- **Modern C++23**
- **GUI target** - buildable application stub

### Design Philosophy

1. **Backends are CMake options** - Embree is `ARGUS_ENABLE_EMBREE_BACKEND`, on by default
2. **Fetch release binaries** - Embree is downloaded while configuring, not compiled with the project
3. **Fetch only what a build needs** - Embree is downloaded when its option is on, and pybind11 only when Python bindings are enabled
4. **One glue target** - `argus::argus` carries the enabled C++ modules; C translation units see only the C headers

<a href="#readme-top">↑ Back to Top</a>

---

## Modules

| Module            | Description                                          | Default |
| ----------------- | ---------------------------------------------------- | ------- |
| `core`            | Foundation, shared geometry, and the problem context | ON      |
| `algo`            | Optimization algorithm                               | ON      |
| `common`          | Scene and device configs, ray patterns, and import   | ON      |
| `sim`             | Simulation and the Embree backend                    | ON      |
| `argus`           | C++ umbrella header `argus.hpp`                      | ON      |
| `gui`             | GUI application stub                                 | ON      |
| `bindings/c`      | C API for algo and sim                               | OFF     |
| `bindings/python` | Python package `argus`                               | OFF     |

```bash
cmake --preset linux-gcc-debug -DARGUS_BUILD_SIM=OFF -DARGUS_BUILD_PYTHON_BINDINGS=OFF
```

Enabled options are also compiler definitions: `ARGUS_ENABLE_EMBREE_BACKEND`, `ARGUS_ENABLE_ALGO` (`ARGUS_BUILD_ALGO`), and `ARGUS_ENABLE_SIM` (`ARGUS_BUILD_SIM`). `ARGUS_BUILD_COMMON` defines `ARGUS_ENABLE_COMMON`. The umbrella headers include enabled modules.

<a href="#readme-top">↑ Back to Top</a>

---

## Getting Started

### Requirements

| Tool             | Minimum                         | Recommended                     |
| ---------------- | ------------------------------- | ------------------------------- |
| **CMake**        | 3.30+                           | 3.31+                           |
| **C++ compiler** | GCC 14+, Clang 19+, MSVC 19.34+ | GCC 15+, Clang 21+              |
| **Python**       | 3.11+ (bindings and `scripts/`) | 3.11+ (bindings and `scripts/`) |

```bash
git clone https://github.com/RexarX/argus.git
cd argus
```

### Installing Dependencies

Argus CMake targets enable `NOSTD_TYPES_NO_NAMESPACE` for C++ consumers.
Define it before including any `nostd` header when compiling against Argus
headers outside CMake.

With `ARGUS_ENABLE_EMBREE_BACKEND=ON` (the default), CMake downloads the CPU archive from the [Embree v4.4.1 release](https://github.com/RenderKit/embree/releases/tag/v4.4.1) into `.cpm_cache/embree` and imports it. The first configure needs network access. Later configures reuse the archive. Turn the option off to skip the download.

Published CPU archives:

| Platform     | Archive                            |
| ------------ | ---------------------------------- |
| Windows x64  | `embree-4.4.1.x64.windows.zip`     |
| Linux x86_64 | `embree-4.4.1.x86_64.linux.tar.gz` |
| macOS x86_64 | `embree-4.4.1.x86_64.macosx.zip`   |
| macOS arm64  | `embree-4.4.1.arm64.macosx.zip`    |

Windows binaries are MSVC import libraries, so use the MSVC or clang-cl preset. Linux arm64 and Windows ARM64 are not in that release. The `.sycl` archives are not used.

pybind11 is required only when `ARGUS_BUILD_PYTHON_BINDINGS=ON`: `find_package(pybind11)` runs first, and [CPM](https://github.com/cpm-cmake/CPM.cmake) fetches v3.1.0 when no 3.x package (`>= 3.1`, `< 4`) is found.

| Dependency | Required     | How it is found                                             |
| ---------- | ------------ | ----------------------------------------------------------- |
| Embree     | 4.4.1 CPU    | Downloaded from the GitHub release into `.cpm_cache/embree` |
| pybind11   | 3.x `>= 3.1` | `find_package`, then CPM                                    |

<a href="#readme-top">↑ Back to Top</a>

### Building

Preset pattern: `{os}-{compiler}-{build_type}`

```bash
cmake --list-presets
cmake --list-presets build
```

#### Linux (GCC)

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug
```

#### Linux (Clang)

```bash
cmake --preset linux-clang-debug
cmake --build --preset linux-clang-debug
```

#### Windows (MSVC + Ninja)

From a shell where `vcvars64.bat` has already run:

```bat
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug
```

Or generate a Visual Studio solution:

```bat
cmake --preset windows-vs-debug
```

The MSVC preset keeps `cl.exe` as the host compiler and links the fetched Embree import library. `embree4.dll`, `tbb12.dll`, and `tbbmalloc.dll` are copied next to each example and next to `argus.<abi>.pyd`.

#### macOS (Clang)

```bash
cmake --preset macos-clang-debug
cmake --build --preset macos-clang-debug
```

#### Recommended developer flags

```bash
cmake --preset linux-gcc-debug \
  -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
  -DARGUS_DEVELOPER_MODE=ON
```

| Option                                       | Default                   | Notes                                                               |
| -------------------------------------------- | ------------------------- | ------------------------------------------------------------------- |
| `ARGUS_BUILD_ALGO`                           | ON (top-level)            | Algorithm module                                                    |
| `ARGUS_ENABLE_EMBREE_BACKEND`                | ON                        | Fetch and link Embree 4.4.1 CPU binaries                            |
| `ARGUS_BUILD_SIM`                            | ON (top-level)            | Simulation module                                                   |
| `ARGUS_BUILD_COMMON`                         | ON                        | Configs and asset import. Defaults to the initial sim setting       |
| `ARGUS_BUILD_GUI`                            | ON (top-level)            | `argus_gui` application stub                                        |
| `ARGUS_GUI_NFD_WAYLAND`                      | ON (Linux)                | nfd Wayland file dialogs; needs wayland-protocols at configure time |
| `ARGUS_GUI_NFD_X11`                          | ON (Linux)                | nfd X11 file dialogs                                                |
| `ARGUS_GUI_NFD_USE_SYSTEM_WAYLAND_PROTOCOLS` | ON (Linux, if Wayland on) | Use `/usr/share/wayland-protocols` instead of downloading XML       |
| `ARGUS_WAYLAND_PROTOCOLS_DIR`                | empty (Linux)             | Override search path for system wayland-protocols XML               |
| `ARGUS_BUILD_C_BINDINGS`                     | OFF                       | C99 API                                                             |
| `ARGUS_BUILD_PYTHON_BINDINGS`                | OFF                       | pybind11 modules                                                    |
| `ARGUS_BUILD_TESTS`                          | OFF                       | Build the doctest executable and register it with CTest             |
| `ARGUS_USE_MIMALLOC`                         | ON                        | Use mimalloc through Argus’s default `nostd` allocator              |
| `ARGUS_BUILD_EXAMPLES`                       | ON (top-level)            | `basic_example`, `basic_c_example`, `basic_python_example`          |
| `ARGUS_BUILD_SHARED`                         | OFF                       | One shared library instead of static archives                       |
| `ARGUS_DEVELOPER_MODE`                       | OFF                       | Sanitizers in Debug                                                 |
| `ARGUS_ENABLE_RELEASE_LTO`                   | ON (top-level)            | Full LTO for Release                                                |
| `ARGUS_ENABLE_LTO_RELWITHDEBINFO`            | OFF                       | Thin / incremental LTO for RelWithDebInfo                           |
| `ARGUS_LINKER`                               | `AUTO` top-level          | `AUTO`, `MOLD`, `LLD`, `RAD`, `DEFAULT`                             |
| `ARGUS_ENABLE_WARNINGS_AS_ERRORS`            | OFF                       |                                                                     |
| `ARGUS_ENABLE_INSTALL`                       | OFF                       | Install rules and `argusConfig.cmake`                               |
| `ARGUS_PYBIND11_VERSION`                     | `3.1.0`                   | CPM tag when find_package misses                                    |

### Run Tests

```bash
cmake --preset linux-gcc-debug -DARGUS_BUILD_TESTS=ON
cmake --build --preset linux-gcc-debug
ctest --preset linux-gcc-debug --output-on-failure
```

### Run Examples

```bash
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug --target basic_example config_example scene_example bistro_example
./bin/examples/debug-linux-x64/basic_example joint
./bin/examples/debug-linux-x64/config_example configs/lidars/ouster-os0-32-rev7.1.json configs/mirrors/bistro.json
```

On Windows the same target is `basic_example` under `bin/examples/debug-windows-x64/`.

`basic_example` accepts `mirror` (default), `lidar`, `joint`, or `mount`.
It prints the search bounds and the change in covered target area. See the [device presets](configs/README.md) for hardware assumptions and the [Bistro guide](examples/BISTRO.md) for the scene and optimization commands.

### C and Python bindings

```bash
cmake --preset linux-gcc-debug -DARGUS_BUILD_GUI=OFF -DARGUS_BUILD_C_BINDINGS=ON -DARGUS_BUILD_PYTHON_BINDINGS=ON
cmake --build --preset linux-gcc-debug --target basic_c_example basic_python_example
./bin/examples/debug-linux-x64/basic_c_example
```

The examples scan a triangle with Embree, compute voxel coverage, and maximize a bounded objective. The C API uses `<argus/argus.h>` and the CMake target `argus::c`. With `ARGUS_ENABLE_INSTALL=ON`, installed consumers can use `find_package(argus CONFIG REQUIRED)`. C99 clients of the static library also need the C++ runtime at link time.

The Python example target imports the extension with `PYTHONPATH` set to `bin/python/debug-linux-x64/` or `bin/python/debug-windows-x64/`. Algorithm functions and types are available directly from `argus`; simulation APIs are in `argus.sim`. API availability follows the corresponding CMake options. The callback backend is available without Embree.

Python bindings require NumPy at runtime.

<a href="#readme-top">↑ Back to Top</a>

---

## Using as a Dependency

Consumers should turn off examples and bindings they do not need:

```cmake
set(ARGUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ARGUS_BUILD_PYTHON_BINDINGS OFF CACHE BOOL "" FORCE)
```

Configure downloads the Embree CPU binaries when `ARGUS_ENABLE_EMBREE_BACKEND` is ON. Set it to OFF to skip that download.

### Method 1: `add_subdirectory`

```cmake
cmake_minimum_required(VERSION 3.30)
project(MyTool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)

add_subdirectory(third_party/argus)

add_executable(my_tool src/main.cpp)
target_link_libraries(my_tool PRIVATE argus::argus)
```

### Method 2: `FetchContent`

```cmake
include(FetchContent)

FetchContent_Declare(
    argus
    GIT_REPOSITORY https://github.com/RexarX/argus.git
    GIT_TAG main
    GIT_SHALLOW TRUE
)

set(ARGUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ARGUS_BUILD_PYTHON_BINDINGS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(argus)

add_executable(my_tool src/main.cpp)
target_link_libraries(my_tool PRIVATE argus::argus)
```

### Method 3: CPM

```cmake
include(cmake/CPM.cmake)

CPMAddPackage(
    NAME argus
    GITHUB_REPOSITORY RexarX/argus
    GIT_TAG main
    OPTIONS
        "ARGUS_BUILD_EXAMPLES OFF"
        "ARGUS_BUILD_PYTHON_BINDINGS OFF"
)

add_executable(my_tool src/main.cpp)
target_link_libraries(my_tool PRIVATE argus::argus)
```

### Method 4: Installed Package (`find_package`)

```bash
cmake --preset linux-gcc-debug -DARGUS_ENABLE_INSTALL=ON
cmake --build --preset linux-gcc-debug
cmake --install build/linux-gcc-debug --prefix /opt/argus
```

```cmake
list(APPEND CMAKE_PREFIX_PATH "/opt/argus")
find_package(argus CONFIG REQUIRED)

add_executable(my_tool src/main.cpp)
target_link_libraries(my_tool PRIVATE argus::argus)
```

Installed files: `argusConfig.cmake`, `argusConfigVersion.cmake`, `argusTargets.cmake` ([`cmake/Install.cmake`](cmake/Install.cmake)). When the algorithm module was built with Embree, the package also installs those binaries and the config calls `find_dependency(embree)`.

<a href="#readme-top">↑ Back to Top</a>

---

## Documentation

### JSON scenes and device presets

Use `<argus/scene_config.hpp>` with `argus::argus` or the static
`argus::common` target for scene I/O. With
simulation and algorithms enabled, `<argus/scene_placement.hpp>` and
`argus::argus` also provide `prepare_scene`, `optimize_scene`, and
`apply_scene_winner`. Pass an existing simulation instance and any scoring
terms to `prepare_scene`. Apply a successful result explicitly, then call
`save_scene_config` to persist it. Release the editable and prepared scene
owners with `destroy`.

Standalone presets use `<argus/lidar_config.hpp>` and `<argus/mirror_config.hpp>`.
`load_lidar_config` and `load_mirror_config` return owned Argus records with
absolute asset paths. Edit their fields, save with `save_lidar_config` or
`save_mirror_config`, then release their buffers with `destroy`. Loading a
preset of the other device kind returns `Error::INVALID`. Scene devices expose
`config.lidar` and `config.mirror`, selected by `config.kind`.
Temporary path buffers use nostd temporary storage. The application controls
when that storage is reset. Returned records use the allocator supplied to load.

A version 1 scene can look like this:

```json
{
  "version": 1,
  "environment": "meshes/room.obj",
  "coverage": { "voxel": 0.5 },
  "optimizer": { "method": "hybrid", "seed": 17, "batch_size": 4 },
  "devices": [
    {
      "id": "scanner",
      "config": {
        "kind": "lidar",
        "range": 25,
        "scan_angle_scale": 1,
        "pattern": {
          "horizontal_fov": 2,
          "vertical_fov": 0.8,
          "columns": 64,
          "rows": 16
        },
        "display": { "path": "meshes/lidar.obj", "scale": 1 }
      },
      "position": [1, 0.8, 2],
      "orientation": [0, 0, 0],
      "optimize": true,
      "bounds": { "x": [0, 3], "pitch": [0, 0] }
    }
  ]
}
```

- Position is in metres and orientation is `[yaw, pitch, roll]` in radians.
  `bounds` accepts `x`, `y`, `z`, `yaw`, `pitch`, and `roll`, plus
  `scan_angle_scale` and `range` for a LiDAR or `width` and `height` for
  a mirror. Set `optimize` for each device. Omitted bounds retain authored
  values and equal endpoints pin fields. Disabled devices keep their
  authored placement and remain active in simulation and collision checks.
- A mirror config uses `kind: "mirror"` with physical `width` and `height`.
  A LiDAR can use `"pattern": { "path": "directions.json" }` with a separate
  `{ "version": 1, "directions": [[0, 0, 1]] }` file of local unit vectors.
  A preset contains `version` and one `config`. `import_device_preset`
  copies the config, including any display or collider defaults, into a new
  device. Asset paths resolve relative to their declaring file and are rebased
  on Save As.
- Collision checks default to enabled. For a LiDAR with the default collider,
  the display mesh at its declared scale supplies the housing geometry.
  Mirrors default to their physical rectangle. A custom `collider` in the
  config can use `kind: "box"` or `"rectangle"` with `half_extent` and
  optional `center`, `"sphere"` with `radius` and optional `center`, or
  `"mesh"` with `path` and optional `solid`. The top-level
  `environment_solid` flag defaults to false and requires a watertight,
  consistently outward-oriented mesh when enabled.
- `coverage.voxel` sets voxel edge length in metres. Optional `coverage.dims`
  is `[x, y, z]`; omit it or use `[0, 0, 0]` to size the grid automatically
  from environment bounds. Explicit dimensions must enclose the environment
  with one voxel of padding on every side. The `scene_example --optimize`
  command scores the fraction of target surface voxels seen by the LiDARs.
- An optional device `mount` specifies allowed `triangles` in imported mesh
  order, a selected `triangle`, and barycentric `anchor: [u, v]`. Optional
  `attachment` is a local point and defaults to the device origin. The
  `sliding` defaults to false. `align_to_surface_normal` defaults to true for
  each mounted LiDAR or mirror. Set it to false to retain the authored
  orientation without surface-normal alignment. A disabled sliding device
  stays at its saved anchor. Mounted position bounds constrain the resolved
  world origin.
- `optimizer` accepts `hybrid`, `adaptive_hybrid`,
  `differential_evolution`, or `random`. Defaults are seed `0`,
  `evaluations: 256`, `population: 16`, `mutation: 0.8`,
  `crossover: 0.9`, and `batch_size: 4`. Optional `worker_count` defaults to
  four workers, or the available core count if lower. An explicit count can
  exceed the core count. The number of active workers is bounded by the batch
  size. Set `worker_count: 1` for batches evaluated on the calling thread.
  A supplied synchronous dispatcher controls its own worker count.

- [Embree](https://github.com/RenderKit/embree) - CPU ray tracing used by the first backend
- [Embree v4.4.1](https://github.com/RenderKit/embree/releases/tag/v4.4.1) - binaries CMake downloads

<a href="#readme-top">↑ Back to Top</a>

---

## Development

### Code formatting

```bash
python scripts/format.py
python scripts/format.py --check
```

### Other scripts

```bash
python scripts/lint.py --build-dir build/linux-gcc-debug
```

<a href="#readme-top">↑ Back to Top</a>

---

## License

Distributed under the MIT License. See [LICENSE][license-url] for details.

<a href="#readme-top">↑ Back to Top</a>

---

## Contact

**RexarX** - who727cares@gmail.com

**Project:** [github.com/RexarX/argus](https://github.com/RexarX/argus)

<a href="#readme-top">↑ Back to Top</a>

<!-- MARKDOWN LINKS & IMAGES -->

[license-shield]: https://img.shields.io/github/license/RexarX/argus.svg?style=for-the-badge
[license-url]: https://github.com/RexarX/argus/blob/main/LICENSE
[cpp-shield]: https://img.shields.io/badge/C%2B%2B-23-blue.svg?style=for-the-badge&logo=c%2B%2B
[cpp-url]: https://en.cppreference.com/w/cpp/23
