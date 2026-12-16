# Bistro examples

Download Amazon Lumberyard Bistro and extract `BistroInterior.fbx` and `BistroExterior.fbx` from `Bistro_v5_2.zip`. The assets use metres and +Y up. [NVIDIA ORCA asset page and CC BY 4.0 attribution](https://developer.nvidia.com/orca/amazon-lumberyard-bistro)

Run the demo from the Argus checkout. On Windows MSVC Debug, use:

```powershell
bin/examples/debug-windows-x64/bistro_example.exe interior <path-to-BistroInterior.fbx> configs/lidars/bistro.json
bin/examples/debug-windows-x64/bistro_example.exe exterior <path-to-BistroExterior.fbx> configs/lidars/bistro.json
```

Each run measures the initial layout, searches within the pose bounds of the LiDAR and mirror, then reports verified coverage and gain. The included preset uses the synthetic scan pattern from the original Bistro experiments.

To try the editable scenes, create `scenes/bistro/` and place the two FBX files there. Keep the FBX files local. Paths in the JSON are relative to the scene file.

```powershell
bin/examples/debug-windows-x64/scene_example.exe scenes/bistro_interior.json
bin/examples/debug-windows-x64/scene_example.exe scenes/bistro_exterior.json
```

The scene example scans each authored layout, moves its LiDAR by 0.1 m along +X, and scans it again. Pass `--optimize` after the scene path to search the authored placement bounds for a layout that maximizes ray hits before scanning. This mode requires the algorithm module.

Set the worker limit and batch size independently in the scene JSON. For example, two workers can evaluate a batch of eight candidates.

```json
"optimizer": { "method": "hybrid", "worker_count": 2, "batch_size": 8 }
```

```powershell
bin/examples/debug-windows-x64/scene_example.exe scenes/bistro_interior.json --optimize
```

See the [Bistro benchmark](../benchmarks/bistro/README.md) for the comparison across LiDAR profiles and search methods.
