"""Tune and compare the Argus placement methods on four Bistro LiDAR profiles."""

import argparse
import csv
import json
import math
import subprocess
from itertools import product
from pathlib import Path
from statistics import median

ARGUS = Path(__file__).resolve().parents[2]
SCENES = {"interior": "BistroInterior.fbx", "exterior": "BistroExterior.fbx"}
PROFILES = {
    "Hokuyo UST-10LX": "hokuyo-ust-10lx",
    "Ouster OS0-32": "ouster-os0-32-rev7.1",
    "Ouster OS1-32": "ouster-os1-32-rev7.1",
    "Ouster OS2-32": "ouster-os2-32-rev7",
}
METHODS = ("de", "hybrid", "adaptive", "random")
TUNING_SEEDS = range(100, 103)
TEST_SEEDS = range(200, 208)
TUNING_BUDGET = 128
TEST_BUDGET = 256


def run_matrix(executable, meshes, output, mode, budget, policies, seeds):
    rows = []
    with output.open("x", encoding="utf-8", newline="") as stream:
        writer = None
        for scene, (profile, preset) in product(SCENES, PROFILES.items()):
            config = ARGUS / "configs" / "lidars" / f"{preset}.json"
            pattern = json.loads(config.read_text(encoding="utf-8"))["config"][
                "pattern"
            ]
            rays = pattern["columns"] * pattern["rows"]
            # Rotate policy order by seed to avoid assigning warm-up effects to one method.
            jobs = []
            for index, seed in enumerate(seeds):
                offset = index % len(policies)
                jobs.extend(
                    (method, population, seed)
                    for method, population in policies[offset:] + policies[:offset]
                )
            arguments = [str(value) for job in jobs for value in job]
            command = [
                str(executable),
                scene,
                str(meshes / SCENES[scene]),
                str(config),
                mode,
                str(budget),
                *arguments,
            ]
            print(f"{output.stem}: {scene}, {profile} ({len(jobs)} runs)", flush=True)
            result = subprocess.run(
                command, check=True, stdout=subprocess.PIPE, text=True
            )
            cell_rows = list(csv.DictReader(result.stdout.splitlines()))
            if len(cell_rows) != len(jobs):
                raise ValueError(
                    f"{scene}/{profile}: expected {len(jobs)} benchmark rows"
                )
            for row, (method, population, seed) in zip(cell_rows, jobs, strict=True):
                initial = row["initial_joint" if mode == "joint" else "initial_bare"]
                coverage = [
                    float(row[key])
                    for key in ("final", "final_bare", "initial_joint", "initial_bare")
                ]
                if (
                    (row["method"], int(row["population"]), int(row["seed"]))
                    != (method, population, seed)
                    or int(row["budget"]) != budget
                    or int(row["rays"]) != rays
                    or int(row["replays"]) != 1
                    or int(row["feasible"]) + int(row["collisions"]) != budget
                    or not all(0 <= score <= 1 for score in coverage)
                    or not float(row["final"]) >= float(initial)
                    or not 0 < float(row["seconds"]) < math.inf
                ):
                    raise ValueError(f"{scene}/{profile}: invalid benchmark row {row}")
                rows.append(dict(scene=scene, profile=profile, mode=mode, **row))
            if writer is None:
                writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
                writer.writeheader()
            writer.writerows(rows[-len(jobs) :])
            stream.flush()
    return rows


def get_cell_medians(rows, method, population):
    return [
        median(
            float(row["final"])
            for row in rows
            if row["scene"] == scene
            and row["profile"] == profile
            and row["method"] == method
            and int(row["population"]) == population
        )
        for scene, profile in product(SCENES, PROFILES)
    ]


def tune(rows, candidates):
    scores = {
        policy: sum(get_cell_medians(rows, *policy)) / (len(SCENES) * len(PROFILES))
        for policy in candidates
    }
    policies = [
        max(
            (policy for policy in candidates if policy[0] == method),
            key=lambda policy: (scores[policy], -policy[1]),
        )
        for method in METHODS
    ]
    winner = max(policies, key=scores.__getitem__)
    return policies, winner, scores


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("bistro_mesh_directory", type=Path)
    parser.add_argument("output_directory", type=Path)
    args = parser.parse_args()
    executable = args.executable.resolve(strict=True)
    meshes = args.bistro_mesh_directory.resolve(strict=True)
    for filename in SCENES.values():
        (meshes / filename).resolve(strict=True)
    output = args.output_directory
    output.mkdir()

    candidates = list(product(METHODS[:-1], (8, 16, 32))) + [("random", 16)]
    tuning = run_matrix(
        executable,
        meshes,
        output / "tuning.csv",
        "joint",
        TUNING_BUDGET,
        candidates,
        TUNING_SEEDS,
    )
    policies, winner, scores = tune(tuning, candidates)
    selection = {
        "tuned_populations": dict(policies),
        "selected_method": winner[0],
        "tuning_macro_median_coverage": [
            {
                "method": method,
                "population": population,
                "score": scores[method, population],
            }
            for method, population in candidates
        ],
    }
    (output / "selection.json").write_text(
        json.dumps(selection, indent=2) + "\n", encoding="utf-8"
    )
    run_matrix(
        executable,
        meshes,
        output / "joint.csv",
        "joint",
        TEST_BUDGET,
        policies,
        TEST_SEEDS,
    )
    run_matrix(
        executable,
        meshes,
        output / "bare.csv",
        "bare",
        TEST_BUDGET,
        [winner],
        TEST_SEEDS,
    )


if __name__ == "__main__":
    main()
