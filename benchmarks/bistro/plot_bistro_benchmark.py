"""Plot paired coverage differences from the Bistro benchmark CSV files."""

import argparse
import csv
import json
from pathlib import Path
from statistics import median

import matplotlib.pyplot as plt
from benchmark_bistro import PROFILES, SCENES, TEST_SEEDS
from matplotlib.ticker import FuncFormatter, MaxNLocator


def read_scores(path, method):
    with path.open(encoding="utf-8", newline="") as stream:
        rows = [row for row in csv.DictReader(stream) if row["method"] == method]
    paired = {(row["scene"], row["profile"], int(row["seed"])): row for row in rows}
    if len(paired) != len(rows):
        raise ValueError(f"{path}: duplicate scene, profile and seed")
    return paired


def plot(results, output):
    selection = json.loads((results / "selection.json").read_text(encoding="utf-8"))
    method = selection["selected_method"]
    joint = read_scores(results / "joint.csv", method)
    bare = read_scores(results / "bare.csv", method)
    expected = {
        (scene, profile, seed)
        for scene in SCENES
        for profile in PROFILES
        for seed in TEST_SEEDS
    }
    if joint.keys() != expected or bare.keys() != expected:
        raise ValueError("Expected one matched result per scene, profile and test seed")

    plt.rcParams.update({"font.size": 13, "pdf.fonttype": 42})
    plt.rcParams["axes.unicode_minus"] = False
    figure, axes = plt.subplots(1, 2, sharex=True, sharey=True, figsize=(8.8, 3.35))
    labels = [profile.split(" ", 1)[1] for profile in PROFILES]
    treatments = (
        ("Та же поза лидара", "o", "#0072B2", -0.15),
        ("Отдельный поиск без зеркала", "s", "#D55E00", 0.15),
    )
    for panel, ((scene, _), axis) in enumerate(zip(SCENES.items(), axes, strict=True)):
        axis.set_axisbelow(True)
        axis.grid(axis="x", color="#dedede", linewidth=0.6)
        axis.axvline(0, color="#555555", linestyle="--", linewidth=1)
        axis.text(
            -0.02, 1.03, f"({chr(97 + panel)})", transform=axis.transAxes, weight="bold"
        )
        for index, profile in enumerate(PROFILES):
            keys = [(scene, profile, seed) for seed in TEST_SEEDS]
            scores = [float(joint[key]["final"]) for key in keys]
            references = (
                [float(joint[key]["final_bare"]) for key in keys],
                [float(bare[key]["final"]) for key in keys],
            )
            for (label, marker, color, offset), reference in zip(
                treatments, references, strict=True
            ):
                differences = [
                    100 * (score - base)
                    for score, base in zip(scores, reference, strict=True)
                ]
                center = median(differences)
                axis.errorbar(
                    center,
                    index + offset,
                    xerr=[[center - min(differences)], [max(differences) - center]],
                    fmt=marker,
                    markersize=5,
                    linewidth=1.3,
                    capsize=3,
                    color=color,
                    label=label if panel == 0 and index == 0 else None,
                )
        axis.set_yticks(range(len(labels)), labels)
        axis.tick_params(axis="both", length=0)
        axis.xaxis.set_major_locator(MaxNLocator(nbins=5, min_n_ticks=4))
        axis.xaxis.set_major_formatter(
            FuncFormatter(lambda value, _: f"{value:g}".replace(".", ","))
        )
        axis.set_ylim(len(labels) - 0.5, -0.5)
        axis.spines[["top", "right", "left"]].set_visible(False)
    figure.subplots_adjust(left=0.19, right=0.97, top=0.85, bottom=0.31, wspace=0.35)
    figure.supxlabel("Разность покрытия, п.п.", y=0.13)
    figure.legend(
        loc="lower center", ncols=2, frameon=False, bbox_to_anchor=(0.5, -0.01)
    )
    figure.savefig(output, metadata={"CreationDate": None})
    plt.close(figure)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results_directory", type=Path)
    parser.add_argument("output_pdf", type=Path)
    args = parser.parse_args()
    plot(args.results_directory, args.output_pdf)
