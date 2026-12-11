#!/usr/bin/env python3

import numpy as np

import argus


def scan_scene(sim) -> None:
    mesh = argus.Mesh(
        np.array([[-2, -2, 4], [0, 2, 4], [2, -2, 4]], dtype=np.float32),
        np.array([[0, 1, 2]], dtype=np.uint32),
    )
    instance = sim.create_instance(sim.EMBREE)
    scene = sim.create_scene(instance, mesh)
    lidar = argus.Lidar(np.array([[0, 0, 1]], dtype=np.float32), distance=10.0)
    hits = sim.cast(scene, [lidar])
    print(f"Scan hit: {int(hits['hit'][0])}, distance: {hits['distance'][0]:.3f} m")
    if hasattr(argus, "Grid"):
        grid = argus.Grid(
            np.array([-4, -4, 0], dtype=np.float32),
            8.0,
            np.array([1, 1, 1], dtype=np.uint32),
        )
        surface = argus.surface_voxels(mesh, grid)
        voxels, area = argus.get_surface(surface)
        coverage = argus.Coverage(
            grid,
            voxels,
            area,
            np.array([0], dtype=np.uint8),
            np.array([1.0], dtype=np.float32),
        )
        score = argus.score(
            [argus.Term(argus.COVERAGE, coverage)], [lidar], hits, surface
        )
        print(f"Coverage: {score:.3f}")


def main() -> None:
    print(f"argus {argus.__version__}")
    sim = getattr(argus, "sim", None)
    if sim is not None and sim.EMBREE in sim.available_backends():
        scan_scene(sim)
    if hasattr(argus, "optimize"):
        params = np.ndarray(1, dtype=np.float32, buffer=argus.reserve(4))
        params[0] = 5
        options = argus.SearchOptions()
        options.seed = 7
        params, score = argus.optimize(
            np.array([(0, 10)], dtype=argus.Bound.dtype),
            lambda values: -((values[0] - 3) ** 2),
            params,
            options,
        )
        print(f"Best parameter: {params[0]:.3f}, score: {score:.3f}")


if __name__ == "__main__":
    main()
