import sys
import csv
import os

# Usage:
# python3 analyze.py <results_file> <transport> <message_size>
#
# Example:
# python3 analyze.py results/tcp/tcp_1024.txt tcp 1024

if len(sys.argv) != 4:
    print(
        "Usage: python3 analyze.py "
        "<results_file> <transport> <message_size>"
    )
    sys.exit(1)

results_file = sys.argv[1]
transport = sys.argv[2].upper()
message_size = int(sys.argv[3])

SUMMARY_FILE = "results/message_size_results.csv"


# --------------------------------------------------
# Load measurements
# --------------------------------------------------

with open(results_file) as f:
    values_ns = [
        int(line.strip())
        for line in f
        if line.strip()
    ]

if not values_ns:
    print(f"No measurements found in {results_file}")
    sys.exit(1)

sorted_values = sorted(values_ns)


# --------------------------------------------------
# Statistics
# --------------------------------------------------

def percentile(p):
    index = int((len(sorted_values) - 1) * p)
    return sorted_values[index]


stats = {
    "min": sorted_values[0] / 1000,
    "p50": percentile(0.50) / 1000,
    "p90": percentile(0.90) / 1000,
    "p99": percentile(0.99) / 1000,
    "p99.9": percentile(0.999) / 1000,
    "max": sorted_values[-1] / 1000,
}


# --------------------------------------------------
# Print
# --------------------------------------------------

print(f"Transport:    {transport}")
print(f"Message size: {message_size} B")
print(f"Count:        {len(sorted_values)}")
print(f"min:          {stats['min']:.2f} us")
print(f"p50:          {stats['p50']:.2f} us")
print(f"p90:          {stats['p90']:.2f} us")
print(f"p99:          {stats['p99']:.2f} us")
print(f"p99.9:        {stats['p99.9']:.2f} us")
print(f"max:          {stats['max']:.2f} us")


# --------------------------------------------------
# Store summary
# --------------------------------------------------

os.makedirs("results", exist_ok=True)

fieldnames = [
    "transport",
    "message_size",
    "min",
    "p50",
    "p90",
    "p99",
    "p99.9",
    "max",
]

rows = []

if os.path.exists(SUMMARY_FILE):
    with open(SUMMARY_FILE, newline="") as f:
        rows = list(csv.DictReader(f))


# Normalize transport names
for row in rows:
    row["transport"] = row["transport"].upper()


# Replace an existing result for the same experiment
rows = [
    row for row in rows
    if not (
        row["transport"] == transport
        and int(row["message_size"]) == message_size
    )
]


rows.append({
    "transport": transport,
    "message_size": message_size,
    "min": stats["min"],
    "p50": stats["p50"],
    "p90": stats["p90"],
    "p99": stats["p99"],
    "p99.9": stats["p99.9"],
    "max": stats["max"],
})


rows.sort(
    key=lambda row: (
        row["transport"],
        int(row["message_size"])
    )
)


with open(SUMMARY_FILE, "w", newline="") as f:
    writer = csv.DictWriter(
        f,
        fieldnames=fieldnames
    )

    writer.writeheader()
    writer.writerows(rows)