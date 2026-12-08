# Device presets

Version 1 device presets store angles in radians and distances in metres. The hardware profiles approximate a scan as a set of fixed rays. Their range is a fixed simulation cutoff at the stated datasheet condition.

- **Ouster OS0-32 Rev 7.1.** 32 elevations across 90.8 degrees and 1,024 azimuth samples per turn. Range is 35 m at 10% reflectivity in 1,024 × 10 Hz mode. [OS0 datasheet](https://data.ouster.io/downloads/datasheets/datasheet-rev7p1-os0.pdf)
- **Ouster OS1-32 Rev 7.1.** 32 elevations across 42.4 degrees and 1,024 azimuth samples per turn. Range is 90 m under the same conditions. [OS1 datasheet](https://data.ouster.io/downloads/datasheets/datasheet-rev7p1-os1.pdf)
- **Ouster OS2-32 Rev 7.** 32 elevations across 22.5 degrees and 1,024 azimuth samples per turn. Range is 200 m at 10% reflectivity in 1,024 × 10 Hz mode. [OS2 datasheet](https://data.ouster.io/downloads/datasheets/datasheet-rev7-v2p5-os2.pdf)
- **Velodyne VLP-16 Puck and Puck Hi-Res.** Both presets use 16 elevations, 1,800 azimuth samples at nominal 0.2-degree spacing, and a 100 m cutoff. The Puck spans 30 degrees vertically. The Hi-Res spans 20 degrees. [Velodyne downloads](https://ouster.com/downloads/velodyne-downloads) · [Puck angular resolution at 10 Hz](https://hexagondownloads.blob.core.windows.net/public/AutonomouStuff/wp-content/uploads/2019/09/LiDAR_Comparison_090419.pdf)
- **Slamtec RPLIDAR A2M12.** At nominal 10 Hz, 1,600 rays span one horizontal turn at 0.225-degree spacing. The preset uses the 12 m range specified for a white target. [A2M12 datasheet](https://www.slamtec.ai/wp-content/uploads/2023/11/LD310_SLAMTEC_rplidar_datasheet_A2M12_v1.0_en.pdf)
- **Hokuyo UST-10LX.** 1,081 rays span a single 270-degree plane at 0.25-degree intervals. Range is 4 m at 10% diffuse reflectivity. [Manufacturer specification](https://www.hokuyo-aut.jp/dl/UST-10LX_Specification.pdf) · [Sample count](https://www.hokuyo-aut.jp/products/data.php?id=32)
- **Bistro.** Synthetic 64 × 16 LiDAR with a 25 m cutoff and a separate 1.2 × 0.8 m mirror preset.

The rotating profiles use one full turn minus one sample interval because the generator includes both endpoints. Elevations use the nominal uniform pattern. The simulator uses a single, fixed range cutoff and does not model minimum range, return timing, or per-channel calibration. Use a direction file with unit vectors if you have calibrated rays.

## Models and paths

The Velodyne, Ouster, and Slamtec presets already reference their [display meshes](../assets/models/lidar/README.md). Placement uses box colliders that approximate the housing. The Ouster OS0 and OS1 share a display mesh that includes a mounting base. Their boxes cover the sensor housing. The Hokuyo preset uses its box and can be paired with the manufacturer's CAD after tessellation. [Hokuyo CAD source](https://www.hokuyo-aut.jp/search/single.php?serial=167)

Every asset path is relative to the JSON file that contains it. For example, a preset under `configs/lidars/` reaches its model through `../../assets/models/lidar/`. A scene under `scenes/` can reference geometry in `../assets/` or files next to the scene. The launch directory only matters when locating the JSON file itself. Saving rebases asset paths to the destination JSON, and paths on another drive or share stay absolute.

To use another mesh, export triangles aligned to the LiDAR origin with +Y up, +Z forward, and metres as units. Add `"display": {"path": "relative/path/to/sensor.obj", "scale": 1.0}` inside `config`. The placement collider is configured separately.
