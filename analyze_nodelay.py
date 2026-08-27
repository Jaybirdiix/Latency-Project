import csv
from pathlib import Path

import matplotlib.pyplot as plt


SIZES = [8, 16, 32, 64, 128, 256, 512, 1024]

RESULT_DIR = Path("results/tcp_nodelay")
OUTPUT_FILE = RESULT_DIR / "summary.csv"
PLOT_FILE = RESULT_DIR / "nodelay_p50.png"

MODES = {
    "single_off": "Single write, Nagle",
    "single_on": "Single write, TCP_NODELAY",
    "split_off": "Split writes, Nagle",
    "split_on": "Split writes, TCP_NODELAY",
}


def percentile(values, p):
    """Return percentile from an already sorted list."""
    index = int((len(values) - 1) * p)
    return values[index]


def load_latencies(filename):
    """Load nanosecond latency measurements from a text file."""
    with filename.open() as f:
        return [
            int(line.strip())
            for line in f
            if line.strip()
        ]


def summarize(values):
    """Return latency statistics in microseconds."""
    values.sort()

    return {
        "min_us": values[0] / 1000,
        "p50_us": percentile(values, 0.50) / 1000,
        "p90_us": percentile(values, 0.90) / 1000,
        "p99_us": percentile(values, 0.99) / 1000,
        "p99_9_us": percentile(values, 0.999) / 1000,
        "max_us": values[-1] / 1000,
    }


def collect_results():
    results = {}

    for mode in MODES:
        for size in SIZES:
            filename = RESULT_DIR / mode / f"tcp_{size}.txt"

            if not filename.exists():
                print(f"Missing result: {filename}")
                continue

            values = load_latencies(filename)

            if not values:
                print(f"Empty result: {filename}")
                continue

            results[(mode, size)] = summarize(values)

    return results


def write_csv(results):
    fieldnames = [
        "mode",
        "message_size_bytes",
        "min_us",
        "p50_us",
        "p90_us",
        "p99_us",
        "p99_9_us",
        "max_us",
    ]

    with OUTPUT_FILE.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()

        for mode in MODES:
            for size in SIZES:
                stats = results.get((mode, size))

                if stats is None:
                    continue

                writer.writerow({
                    "mode": mode,
                    "message_size_bytes": size,
                    **stats,
                })


def print_table(results, percentile_name):
    print()
    print(f"{percentile_name} latency (µs)")
    print()

    header = f"{'size':>8}"

    for label in MODES.values():
        header += f"  {label:>28}"

    print(header)
    print("-" * len(header))

    for size in SIZES:
        stats = [
            results.get((mode, size))
            for mode in MODES
        ]

        if not all(stats):
            continue

        line = f"{size:>8}"

        for stat in stats:
            line += f"  {stat[percentile_name]:>28.2f}"

        print(line)


def plot_p50(results):
    plt.figure(figsize=(9, 5))

    for mode, label in MODES.items():
        sizes = []
        latencies_ms = []

        for size in SIZES:
            stats = results.get((mode, size))

            if stats is None:
                continue

            sizes.append(size)

            # Stored statistics are in microseconds;
            # convert to milliseconds for the plot.
            latencies_ms.append(stats["p50_us"] / 1000)

        plt.plot(
            sizes,
            latencies_ms,
            marker="o",
            label=label,
        )

    plt.xscale("log", base=2)

    plt.xlabel("Message size (bytes)")
    plt.ylabel("Median RTT (ms)")
    plt.title("Effect of TCP_NODELAY with ~20 ms RTT")
    plt.legend()
    plt.grid(alpha=0.25)

    plt.tight_layout()
    plt.savefig(PLOT_FILE, dpi=200)
    plt.close()

    print(f"\nSaved plot to {PLOT_FILE}")

def main():
    results = collect_results()

    write_csv(results)

    print("\nTCP write-pattern / TCP_NODELAY comparison")

    print_table(results, "p50_us")
    print_table(results, "p99_us")

    plot_p50(results)

    print(f"Saved summary to {OUTPUT_FILE}")


if __name__ == "__main__":
    main()