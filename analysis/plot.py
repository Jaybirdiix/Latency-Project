import csv
import matplotlib.pyplot as plt

RESULTS_FILE = "results/message_size_results.csv"


# --------------------------------------------------
# Load results
# --------------------------------------------------

with open(RESULTS_FILE, newline="") as f:
    rows = list(csv.DictReader(f))

if not rows:
    raise SystemExit("No benchmark results found.")


transports = ["TCP", "UDP", "UNIX"]

all_sizes = sorted(
    set(int(row["message_size"]) for row in rows)
)


def format_size(size):
    if size >= 1024:
        return f"{size // 1024} KiB"

    return f"{size} B"


def plot_percentile(column, ylabel, title):
    plt.figure()

    for transport in transports:
        transport_rows = [
            row
            for row in rows
            if row["transport"] == transport
        ]

        if not transport_rows:
            continue

        transport_rows.sort(
            key=lambda row: int(row["message_size"])
        )

        sizes = [
            int(row["message_size"])
            for row in transport_rows
        ]

        values = [
            float(row[column])
            for row in transport_rows
        ]

        plt.plot(
            sizes,
            values,
            marker="o",
            label=transport
        )

    plt.xscale("log", base=2)

    plt.xticks(
        all_sizes,
        [format_size(size) for size in all_sizes],
        rotation=45
    )

    plt.xlabel("Message size")
    plt.ylabel(ylabel)
    plt.title(title)

    plt.legend()
    plt.grid(True, alpha=0.3)

    plt.tight_layout()


# Typical latency
plot_percentile(
    "p50",
    "p50 RTT (µs)",
    "Median RTT vs Message Size"
)

# Tail latency
plot_percentile(
    "p99",
    "p99 RTT (µs)",
    "p99 RTT vs Message Size"
)

plt.show()