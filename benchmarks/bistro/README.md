# Bistro benchmark

Use the two [Bistro FBX assets](../../examples/BISTRO.md). Configure from the Argus checkout.

Build `bistro_benchmark` from the current checkout with Embree enabled. The driver requires Python 3.10 or later. Figure generation requires Matplotlib. Use an optimized build and run the benchmark on its own if you want to compare timings.

```powershell
cmake --preset windows-msvc-relwithdebinfo -DARGUS_BUILD_BENCHMARKS=ON
cmake --build --preset windows-msvc-relwithdebinfo --target bistro_benchmark
python benchmarks/bistro/benchmark_bistro.py bin/benchmarks/relwithdebinfo-windows-x64/bistro_benchmark.exe <directory-containing-both-FBX-files> <new-results-directory>
python benchmarks/bistro/plot_bistro_benchmark.py <results-directory> bistro-mirror-effects.pdf
```

The benchmark runs the UST-10LX and Ouster OS0-32, OS1-32 and OS2-32 presets at full preset resolution. Run it from any directory. The output directory must be new so previous results cannot be overwritten.

Population sizes 8, 16 and 32 are tested for DE and both hybrids in all eight scene/profile combinations. Random search uses the same budget with no population tuning. Tuning uses 128 candidates per run and seeds 100–102. Average the eight cell medians with equal weight to choose one population per method and one method for the mirror comparison. Population ties favor the smaller size. All methods use their selected settings at 256 candidates with seeds 200–207. These seeds also run the selected method with only the LiDAR present, allowing five pose variables instead of ten. Both modes count the starting pose and rejected candidates in the budget. Score replay is extra and must reproduce the search result.

`tuning.csv` and `joint.csv` contain the joint-pose runs. `bare.csv` contains independent runs without a mirror. In all three, `initial_joint`, `initial_bare`, `final` and `final_bare` are area fractions. `final_bare` is measured after removing the mirror at the selected LiDAR pose. Compare it with `final` within a joint row for the net mirror effect at a fixed LiDAR pose. To compare the two separately optimized layouts, pair the joint and bare rows by seed, scene and profile and subtract the bare `final` from the joint `final`. Poses use metres and radians, with both rolls fixed at zero. Mirror pose columns in `bare.csv` carry the unused initial pose. `seconds` measures the serial placement API call, including collision setup and score replay. Scene import, construction of the ray-tracing scene, and separate mirror-off scans are outside this timing.

The archived `bistro-results/` run used the library at `6e1423334ed41f3a04c06ee53b00a09834546e75`, MSVC 19.51.36256 x64 RelWithDebInfo with optimization and without LTO, Embree 4.4.1 and AMD Ryzen 5 5600. The input FBX files from Amazon Lumberyard Bistro (CC BY 4.0) had these SHA-256 digests.

| File                 | SHA-256                                                            |
| -------------------- | ------------------------------------------------------------------ |
| `BistroInterior.fbx` | `F18AEA42854112E59752F14596E557C3D011E3526CAF6A1BD55CE0E51881C11E` |
| `BistroExterior.fbx` | `471991629C7E35A88338C48F3565390AD19CC5D1D7C7E067FC2A60B4F3B5F195` |

The range limits use the manufacturers' 10% reflectivity specifications. Argus models a uniform azimuth/elevation grid, nominal range and housing geometry. Real per-beam calibration, minimum range and received intensity are outside the model.

- [Hokuyo UST-10LX specification](https://hokuyo-usa.com/application/files/6716/8451/4574/Hokuyo_-_UST-10LX_-_Spec_Sheet_-_Final.pdf)
- [Ouster OS0 Rev 7.1 datasheet](https://data.ouster.io/downloads/datasheets/datasheet-rev7p1-os0.pdf)
- [Ouster OS1 Rev 7.1 datasheet](https://data.ouster.io/downloads/datasheets/datasheet-rev7p1-os1.pdf)
- [Ouster OS2 Rev 7 datasheet](https://data.ouster.io/downloads/datasheets/datasheet-rev7-v2p5-os2.pdf)
