# Network Latency Benchmarking

Goal: to take my simple C echo server and see how low I can get the latency! I began with a simple 8 byte message and timed how long it took for the server to send it back to the client.

The benchmark measures round-trip latency across TCP, UDP, and Unix domain sockets while varying message size, TCP write behavior, network RTT, CPU contention, and blocking strategy.

NEXT STEPS - TWO LAPTOPS

---


## Benchmark Setup
- C client/server
- macOS / M2 Max
- CLOCK_MONOTONIC_RAW
- 1,000 warmup requests
- 10,000 measured requests
- p50 / p99 / p99.9
- transports and variables tested

---


## Key Results

| Experiment | Result |
|---|---|
| Unix sockets vs TCP | ~6 µs vs ~15 µs p50 for small messages |
| Unix socket message size | Sharp latency increase immediately above 8 KiB |
| UDP vs TCP | UDP was not significantly faster than TCP on loopback |
| `TCP_NODELAY` on loopback | Almost no measurable effect |
| `TCP_NODELAY` at ~20 ms RTT | Split-write RTT fell from ~41 ms to ~21 ms |
| CPU contention | Median remained relatively stable while tail latency increased dramatically |
| Scheduler tracing | Runnable wait increased from ~2 µs to hundreds of µs under contention |
| Busy polling | Benefits depended strongly on CPU contention |

---
## 1. Transport and Message Size

I began by comparing the roud-trip latency times across three local transports:
- TCP over loopback
- UDP over loopback
- Unix domain sockets

For small messages (<8KiB) I found that Unix domain sockets were much faster than either TCP or UDP.

The median RTTs were about:

| Transport | Small-message p50 |
|---|---:|
| Unix domain socket | ~6 µs |
| TCP loopback | ~15 µs |
| UDP loopback | ~17 µs |

TCP and UDP were nearly flat in the first 8KiB, implying that message size was less important for latency than other factors such as the number of syscalls, amount of kernel processing required, and scheduling specifics are more important in this regard.

![Transport latency](results/images/median_msg_sizes.png)
![Transport latency](results/images/tail_latencies_msg_sizes.png)

### Unix Domain Sockets and 8+ KiB Messages

I noticed immediatley that the latency for Unix Domain Sockets spiked around 8KiB message sizes. I narrowed down exactly where the spike occured, and was interested to learn it fell exactly on the 8KiB boundary. Realizing the packet might have been split due to message size, I suspected multiple syscalls might be at fault. I added logging of syscalls to test this theory.

| size | p50 | recv() calls |
|---|---|---|
8191 B  |   5.58 µs   |    1
8192 B  |   5.62 µs    |   1
8193 B  |  16.88 µs    |   2

As it turns out, Apple's XNU source for Unix Domain Sockets specifies that the default stream socket buffer size is exactly 8192. Sending more than 8KiB means that the receiver needs to use two recv() calls instead of one, nearly tripling the median RTT.

```shell
(.venv) Celeste-2023-MacBook-Pro:latency_project celestevandokkum$ sysctl net.local.stream.sendspace
net.local.stream.sendspace: 8192
(.venv) Celeste-2023-MacBook-Pro:latency_project celestevandokkum$ sysctl net.local.stream.recvspace
net.local.stream.recvspace: 8192
(.venv) Celeste-2023-MacBook-Pro:latency_project celestevandokkum$ 
```

### UDP Message-Size Limit

Although UDP's latency seemed unaffected by message sizes, they were very quickly limited by them.

```shell
Running udp, 16384 bytes...
send failed: Message too long
```

I found that UDP's datagrams are limited to 9216 bytes. Applications can be designed to send far more data through UDP and coordinate it on the other side (like QUIC!), but UDP does not have a built in method of splitting into multiple packets to handle large sizes.

```shell
sysctl net.inet.udp.maxdgram
net.inet.udp.maxdgram: 9216
```
---

## 2. TCP_NODELAY and Write Patterns

Nagle's algorithm groups TCP packets going to the same source together to reduce the amount of packets being sent out and number of ACKs coming in. Although this can improve efficiency, it also has the potential to trade latency for throughput. Considering latency is the primary goal, I decided to disable this algorithm using `TCP_NODELAY` to see if the latency would improve.

Unfortunately, I found `TCP_NODELAY` had almost no effect. 

| Configuration               | Median RTT |
| --------------------------- | ---------: |
| Single write, Nagle         |  ~15.44 µs |
| Single write, `TCP_NODELAY` |  ~15.41 µs |
| Split writes, Nagle         |  ~18.11 µs |
| Split writes, `TCP_NODELAY` |  ~17.67 µs |

Although I was initially dissapointed, I realized ACKs returned within microseconds on loopback, so there wasn't much of an opportunity for Nagle's algorithm to slow things down. After realizing this limitation, I introduced a ~20 ms RTT. I also split requests into two writes to see if Nagle's algorithm would wait and group them together. The results were quiite profound - median latency increased from ~21 ms to ~42 ms! `TCP_NODELAY` eliminated this second RTT entirely.

TCP write-pattern / TCP_NODELAY comparison

| Configuration             | Loopback RTT | ~20 ms emulated RTT |
| ------------------------- | -----------: | ------------------: |
| Single write, Nagle       |    ~15.44 µs |           ~20.78 ms |
| Single write, TCP_NODELAY |    ~15.41 µs |           ~20.70 ms |
| Split writes, Nagle       |    ~18.11 µs |       **~41.24 ms** |
| Split writes, TCP_NODELAY |    ~17.67 µs |       **~20.67 ms** |

![Image](results/tcp_nodelay/nodelay_p50.png)

This test taught me that disabling Nagle's algorithm does not immediately translate to latency. The optimization depends greatly on both the network RTT and the application's write pattern.

---

## 3. CPU Contention

Next I decided to test how CPU contention affected TCP loopback by running varying numbers of busy workers at the same time as the standard TCP TCP loopback tests.

I found that the median RRT was actually pretty consistent. However, tail latency climbed very quickly!

![Image](results/images/cpu_contention_tail.png)

I used Apple Instruments System Trace to figure out where the extra latency was coming from.

![Image](results/cpu_contention/24 workers.png)

| Workers | Avg runnable wait | Max runnable wait | Avg preempted | Max preempted |
| ------: | ----------------: | ----------------: | ------------: | ------------: |
|       4 |       **2.29 µs** |         512.83 µs |       3.29 µs |      35.67 µs |
|      10 |     **220.48 µs** |           6.95 ms |      27.21 µs |       2.60 ms |
|      24 |     **303.44 µs** |           4.84 ms |      92.90 µs |       3.73 ms |

It seems that the increase in tail latency was coming mostly from scheduling rather than the network stack taking much longer to process each request. CPU contention mostly increased scheduler wake-up latency rather than computation or network-processing time. With more and more busy workers, the time between the client being ready to run (unblocked) and actually running increased, along with the amount of time the client was preempted.

---

## 4. Blocking vs Busy Polling

Normally, socket servers block while waiting for data and the kernel scheduler wakes the process when it's able to do work again. When I learned about sockets, I learned that the more naive approach is busy polling, or constantly checking to see if data is available to be read. While this burns the CPU for no reason (bad), it might also be faster.

I decided to compare busy polling to blocking with the added variable of CPU contention. Given that I had just discovered the amount of scheduling wakeups increases with CPU contention, I thought avoiding wakeups entirely might have dramatic effect. 

![Image](results/busy_poll/busy_poll_comparison.png)


I noticed that when CPU contention was low, blocking produced a lower median latency. However, when the amount of workers was greater than or equal to the number of cores on my computer, busy polling was better for tail latency, if not the median latency. Interesting!

Blocking vs Busy Polling summary

| Workers | Blocking p50 | Busy p50 | Blocking p99 |  Busy p99 | Blocking p99.9 | Busy p99.9 |
| ------: | -----------: | -------: | -----------: | --------: | -------------: | ---------: |
|       0 |     15.46 µs | 16.71 µs |     37.71 µs |  29.25 µs |       52.62 µs |   45.96 µs |
|       4 |     13.62 µs | 21.54 µs |     24.17 µs |  30.79 µs |       34.33 µs |   60.54 µs |
|      10 |     14.96 µs | 26.54 µs |     96.67 µs | 237.00 µs |      582.92 µs | 1845.08 µs |
|      16 |     10.50 µs |  9.25 µs |     45.17 µs |  25.58 µs |       74.96 µs |   84.71 µs |
|      24 |     10.42 µs | 15.58 µs |     47.08 µs |  30.04 µs |      289.88 µs |   64.12 µs |

---

## Cross-Machine Networking

When I started this project, I wanted to learn about latency without needing to account for the messy unpredictability of the networks between two devices. Now that I've learned about some of the variables that affect latency in a controlled environment, I wanted to expand it further! For this next part I set up an old laptop and repeated some of my previous experiments.

- Loopback UDP, TCP, Unix-domain, vs LAN UDP, LAN TCP
- local kernel overhead vs physical network RTT
- wi-fi variability
- TCP_NODELAY behavior across an actual network
- p50 vs tail latency on a real connection

Results will be added here !

---

## Benchmark Methodology

Although I began with my results, it took a little bit to set up an environment where my testing could be trusted! 

### Start Spike

![Image](results/images/start_spike.png)

I realized almost immediately that my test runs would spike in latency before leveling out. I realized that this was due to complusory cache misses, so I added 1,000 warmup runs before the 10,000 I ran for each test.

### Printing Inside the Timed Loop

The second fix was moving my print statements. As you can see from the last image and in this one, the latency seems to become more unpredictable about halfway through.
![Image](results/images/warmup_spike.png)

Instead of printing after each timed event, I added each time to an array that was printed after all computations had completed. This removed console I/O from the timed loop, making runs much more consistent.

#### After fix:
![Image](results/images/consistent.png)

---

## What I learned

There are a lot of exciting components that determine how quickly data moves through networks !! Also, median latency is usually only one piece of the puzzle. Often decreasing the tail latency significantly felt like a much greater achievement.

Here are some of my takeaways from this project:
- A warm up period before measurements is important to avoid the effects of a cold cache
- Unix Domain Sockets (inter-process communication) are *much* faster for small local messages in comparison with TCP. It's p50 was roughly 6 µs in comparison with TCP's 15 µs!
- UDP was *not* significantly faster than TCP for these small loopback requests.
- Set buffer sizes can have dramatic effects on latency. It's important to know which ones exist and where those boundaries lie! (8KiB Unix-socket boundary nearly tripled the median RTT).
- `TCP_NODELAY` depends a lot on application behavior and the network the application sends/receives across.
- CPU contention affected tail latency far more than it affected the median latency.
- Busy polling is a tradeoff. It is *not* an automatic latency decrease. Avoiding scheduler wakeups can be great, but intense CPU consumption can make latency worse.

---

## Usage 
```shell
make
./server
./client
```

Removing the extra RTT:
```shell
sudo pfctl -a 'com.apple/latencylab' -F rules
sudo dnctl pipe delete 1 2
```

---

## Repository Structure

```shell
Latency-Project/
├── README.md
├── Makefile
├── requirements.txt
├── .gitignore
│
├── src/
│   ├── client.c
│   ├── server.c
│   ├── socket_io.c
│   ├── socket_io.h
│   ├── transport.h
│   └── cpu_worker.c
│
├── scripts/
│   ├── build_benchmarks.sh
│   ├── run_benchmarks.sh
│   ├── start_workers.sh
│   ├── test_busy_poll.sh
│   ├── test_cpu_contention.sh
│   ├── test_interactive.sh
│   ├── test_noninteractive.sh
│   ├── test_tcp_nodelay.sh
│   ├── test_udp.sh
│   └── test_unix_boundary.sh
│
├── analysis/
│   ├── analyze.py
│   ├── analyze_busy_poll.py
│   ├── analyze_cpu_contention.py
│   ├── analyze_nodelay.py
│   ├── plot.py
│   └── plottcp.py
│
├── results/
│   ├── images/
│   ├── tcp/
│   ├── udp/
│   ├── unix/
│   ├── unix_boundary/
│   ├── tcp_nodelay/
│   ├── cpu_contention/
│   └── busy_poll/
│
└── build/
```

- `client.c` / `server.c` — configurable echo benchmark for TCP, UDP,
  and Unix domain sockets
- `socket_io.c` / `socket_io.h` — shared socket send/receive helpers
- `transport.h` — transport, message-size, and benchmark configuration
- `cpu_worker.c` — CPU-bound worker used to generate scheduler contention
- `analyze*.py` — percentile analysis and experiment-specific plotting
- `run_benchmarks.sh` — automated message-size benchmark runner
- `test_*.sh` — scripts for individual experiments
- `results/` — raw measurements, CSV summaries, and generated figures