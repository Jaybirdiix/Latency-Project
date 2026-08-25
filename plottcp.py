import csv
import matplotlib.pyplot as plt

RESULTS_FILE = "results/tcp_results.csv"


# --------------------------------------------------
# Load results
# --------------------------------------------------

with open(RESULTS_FILE, newline="") as f:
    rows = list(csv.DictReader(f))

rows.sort(key=lambda row: int(row["message_size"]))

sizes = [int(row["message_size"]) for row in rows]
p50 = [float(row["p50"]) for row in rows]
p99 = [float(row["p99"]) for row in rows]


# --------------------------------------------------
# p50 latency
# --------------------------------------------------

plt.figure()

plt.plot(
    sizes,
    p50,
    marker="o"
)

plt.xscale("log", base=2)

plt.xlabel("Message size (bytes)")
plt.ylabel("p50 RTT (µs)")
plt.title("TCP Loopback Median RTT vs Message Size")

plt.xticks(
    sizes,
    ["8 B", "64 B", "256 B", "1 KiB", "4 KiB", "16 KiB", "64 KiB"]
)

plt.grid(True, alpha=0.3)
plt.tight_layout()


# --------------------------------------------------
# p99 latency
# --------------------------------------------------

plt.figure()

plt.plot(
    sizes,
    p99,
    marker="o"
)

plt.xscale("log", base=2)

plt.xlabel("Message size (bytes)")
plt.ylabel("p99 RTT (µs)")
plt.title("TCP Loopback p99 RTT vs Message Size")

plt.xticks(
    sizes,
    ["8 B", "64 B", "256 B", "1 KiB", "4 KiB", "16 KiB", "64 KiB"]
)

plt.grid(True, alpha=0.3)
plt.tight_layout()


plt.show()