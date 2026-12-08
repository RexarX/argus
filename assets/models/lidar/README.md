# LiDAR display meshes

The source simulations come from [Husarion Components Description at bfe264c](https://github.com/husarion/husarion_components_description/tree/bfe264cbf469b6d190bd084d7a48f9ceb1e6f6d9/husarion_components_description/meshes), under the included [Apache 2.0 license](LICENSE-husarion.txt). These are simulation meshes of the physical housings. See the [device presets](../../../configs/README.md) for optical parameters and manufacturer documentation.

| Argus model              | Upstream mesh       | Local changes                                                                                                                                    |
| ------------------------ | ------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| `velodyne-vlp-16.glb`    | `velodyne_puck.glb` | Move the origin 37.8 mm above the base. Shared by the Puck and Hi-Res presets.                                                                   |
| `ouster-os0-os1.dae`     | `ouster_os01.dae`   | Move the origin 36.18 mm above the base in the source coordinate system. Assimp converts the COLLADA up axis. The mesh includes a mounting base. |
| `ouster-os2-rev7.glb`    | `ouster_os2.glb`    | Move the origin to the source mesh's measurement-axis marker at 78.296 mm.                                                                       |
| `slamtec-rplidar-a2.glb` | `rplidar/a2.glb`    | Use the lens band centre at 29.5 mm as the scan plane and rotate the lens toward +Z.                                                             |

All four models use metres. The preset colliders approximate the sensor housings for placement.
