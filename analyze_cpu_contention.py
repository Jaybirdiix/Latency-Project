import csv
import os
import statistics
import matplotlib.pyplot as plt

RESULT_DIR = "results/cpu_contention"
OUTPUT_FILE = f"{RESULT_DIR}/summary.csv"

LOAD_LEVELS = [0, 1, 2, 4, 6, 8, 9, 10, 11, 12, 13, 14, 16, 20, 24]
# LOAD_LEVELS=(0 1 2 4 6 8 9 10 11 12 13 14 16 20 24)
# LOAD_LEVELS=(0 1 2 4 6 8 9 10 11 12 13 14 16 20)
TRIALS = 3


def percentile(values, p):
    index = int((len(values) - 1) * p)
    return values[index]


# --------------------------------------------------
# Load and analyze each trial
# --------------------------------------------------

rows = []

for load in LOAD_LEVELS:

    load_dir = f"{RESULT_DIR}/load_{load}"

    if not os.path.isdir(load_dir):
        continue

    for trial in range(1, TRIALS + 1):

        filename = f"{load_dir}/trial_{trial}.txt"

        if not os.path.exists(filename):
            continue

        with open(filename) as f:
            values = [
                int(line.strip())
                for line in f
                if line.strip()
            ]

        if not values:
            continue

        values.sort()

        rows.append({
            "workers": load,
            "trial": trial,
            "min": values[0] / 1000,
            "p50": percentile(values, 0.50) / 1000,
            "p90": percentile(values, 0.90) / 1000,
            "p99": percentile(values, 0.99) / 1000,
            "p99.9": percentile(values, 0.999) / 1000,
            "max": values[-1] / 1000,
        })


if not rows:
    raise SystemExit("No CPU contention results found.")


# --------------------------------------------------
# Save per-trial CSV
# --------------------------------------------------

fieldnames = [
    "workers",
    "trial",
    "min",
    "p50",
    "p90",
    "p99",
    "p99.9",
    "max",
]

with open(OUTPUT_FILE, "w", newline="") as f:

    writer = csv.DictWriter(
        f,
        fieldnames=fieldnames
    )

    writer.writeheader()
    writer.writerows(rows)


# --------------------------------------------------
# Print individual trials
# --------------------------------------------------

print()
print("CPU contention results")
print()

print(
    f"{'workers':>8} "
    f"{'trial':>6} "
    f"{'p50':>10} "
    f"{'p99':>10} "
    f"{'p99.9':>10} "
    f"{'max':>10}"
)

print("-" * 62)

for row in rows:

    print(
        f"{row['workers']:>8} "
        f"{row['trial']:>6} "
        f"{row['p50']:>10.2f} "
        f"{row['p99']:>10.2f} "
        f"{row['p99.9']:>10.2f} "
        f"{row['max']:>10.2f}"
    )


# --------------------------------------------------
# Aggregate trials
# --------------------------------------------------

loads = sorted(
    set(row["workers"] for row in rows)
)

p50_medians = []
p99_medians = []
p999_medians = []

print()
print("Median across trials")
print()

print(
    f"{'workers':>8} "
    f"{'p50':>10} "
    f"{'p99':>10} "
    f"{'p99.9':>10}"
)

print("-" * 44)

for load in loads:

    load_rows = [
        row for row in rows
        if row["workers"] == load
    ]

    p50_median = statistics.median(
        row["p50"] for row in load_rows
    )

    p99_median = statistics.median(
        row["p99"] for row in load_rows
    )

    p999_median = statistics.median(
        row["p99.9"] for row in load_rows
    )

    p50_medians.append(p50_median)
    p99_medians.append(p99_median)
    p999_medians.append(p999_median)

    print(
        f"{load:>8} "
        f"{p50_median:>10.2f} "
        f"{p99_median:>10.2f} "
        f"{p999_median:>10.2f}"
    )


# --------------------------------------------------
# Plot
# --------------------------------------------------

plt.figure()

plt.plot(
    loads,
    p50_medians,
    marker="o",
    label="p50"
)

plt.plot(
    loads,
    p99_medians,
    marker="o",
    label="p99"
)

plt.plot(
    loads,
    p999_medians,
    marker="o",
    label="p99.9"
)

plt.yscale("log")

plt.xlabel("Competing CPU workers")
plt.ylabel("TCP loopback RTT (µs)")
plt.title("CPU Contention vs Tail Latency")

plt.xticks(loads)

plt.grid(True, alpha=0.3)
plt.legend()

plt.tight_layout()
plt.show()