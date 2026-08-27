import os
import statistics
import matplotlib.pyplot as plt

RESULT_DIR = "results/busy_poll"
MODES = ["blocking", "busy"]
LOAD_LEVELS = [0, 1, 2, 4, 6, 8, 10, 12, 14, 16, 20, 24]
TRIALS = 3


def percentile(values, p):
    values = sorted(values)
    index = int((len(values) - 1) * p)
    return values[index]


def load_latencies(path):
    with open(path) as f:
        return [int(line.strip()) for line in f if line.strip()]


summary = {}

for mode in MODES:
    summary[mode] = {}
    for load in LOAD_LEVELS:
        p50s = []
        p99s = []
        p999s = []

        for trial in range(1, TRIALS + 1):
            filename = f"{RESULT_DIR}/{mode}/load_{load}/trial_{trial}.txt"
            if not os.path.exists(filename):
                continue

            values = load_latencies(filename)
            if not values:
                continue

            p50s.append(percentile(values, 0.50) / 1000.0)
            p99s.append(percentile(values, 0.99) / 1000.0)
            p999s.append(percentile(values, 0.999) / 1000.0)

        if p50s:
            summary[mode][load] = {
                "p50": statistics.median(p50s),
                "p99": statistics.median(p99s),
                "p99.9": statistics.median(p999s),
            }

print()
print("Blocking vs Busy Polling summary")
print()
print(
    f"{'workers':>8} "
    f"{'blocking p50':>14} "
    f"{'busy p50':>10} "
    f"{'blocking p99':>14} "
    f"{'busy p99':>10} "
    f"{'blocking p99.9':>16} "
    f"{'busy p99.9':>12}"
)
print("-" * 96)

for load in LOAD_LEVELS:
    b = summary["blocking"].get(load)
    u = summary["busy"].get(load)
    if b and u:
        print(
            f"{load:>8} "
            f"{b['p50']:>14.2f} "
            f"{u['p50']:>10.2f} "
            f"{b['p99']:>14.2f} "
            f"{u['p99']:>10.2f} "
            f"{b['p99.9']:>16.2f} "
            f"{u['p99.9']:>12.2f}"
        )

# Build x/y series
x_block = []
block_p50 = []
block_p99 = []
block_p999 = []

x_busy = []
busy_p50 = []
busy_p99 = []
busy_p999 = []

for load in LOAD_LEVELS:
    if load in summary["blocking"]:
        x_block.append(load)
        block_p50.append(summary["blocking"][load]["p50"])
        block_p99.append(summary["blocking"][load]["p99"])
        block_p999.append(summary["blocking"][load]["p99.9"])

    if load in summary["busy"]:
        x_busy.append(load)
        busy_p50.append(summary["busy"][load]["p50"])
        busy_p99.append(summary["busy"][load]["p99"])
        busy_p999.append(summary["busy"][load]["p99.9"])

plt.figure(figsize=(12, 7))

# Same percentile -> same-ish color family
# blocking = darker solid
# busy     = lighter dashed

line_block_p50, = plt.plot(
    x_block, block_p50,
    marker='o', linestyle='-',
    color='tab:blue',
    label='blocking p50'
)

line_busy_p50, = plt.plot(
    x_busy, busy_p50,
    marker='o', linestyle='--',
    color='deepskyblue',
    label='busy p50'
)

line_block_p99, = plt.plot(
    x_block, block_p99,
    marker='o', linestyle='-',
    color='tab:orange',
    label='blocking p99'
)

line_busy_p99, = plt.plot(
    x_busy, busy_p99,
    marker='o', linestyle='--',
    color='goldenrod',
    label='busy p99'
)

line_block_p999, = plt.plot(
    x_block, block_p999,
    marker='o', linestyle='-',
    color='tab:green',
    label='blocking p99.9'
)

line_busy_p999, = plt.plot(
    x_busy, busy_p999,
    marker='o', linestyle='--',
    color='limegreen',
    label='busy p99.9'
)

plt.yscale('log')
plt.xlabel("CPU contention workers")
plt.ylabel("Latency (µs)")
plt.title("Blocking vs Busy Polling: Tail Latency")
plt.grid(True, which='both', alpha=0.3)

# Legend in p50 -> p99 -> p99.9 order
plt.legend(
    handles=[
        line_block_p50, line_busy_p50,
        line_block_p99, line_busy_p99,
        line_block_p999, line_busy_p999
    ],
    loc='upper left'
)

plt.tight_layout()
plt.savefig(f"{RESULT_DIR}/busy_poll_comparison.png", dpi=200)
plt.show()