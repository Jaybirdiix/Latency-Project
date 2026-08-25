# Latency Project

A C program I played around with to learn more about low latency systems and the variables at play. I started with a simple ech server where the client sent a simple 8 byte message and timed how long it took for the server to send it back.

My first discovery was that latency spiked at the beginning before leveling out.
![Image](results/images/start_spike.png)

I quickly realized that this effect comes from cold misses in the cache. After adding a warmup period, most of the tail latencies went away.
![Image](results/images/without_warmup.png)
![Image](results/images/with_warmup.png)
       normal     with warmup
min:   10.08 us   10.04 us
p50:   15.54 us   15.38 us
p90:   29.17 us   22.62 us
p99:   59.46 us   43.29 us
p99.9: 82.54 us   83.67 us
max:   132.62 us  165.33 us

However, as you can see in the first image and in this one, the latency seems to become more unpredictable about halfway through.
![Image](results/images/warmup_spike.png)

This seemed to stem from the print statements. Instead of printing after each timed event, I added each time to an array that was printed after all computations had completed.
![Image](results/images/consistent.png)
As a result, the requests became much mre consistent (note the scale of 10-30 instead of 10-50+).

### Unix Domain Sockets vs TCP Loopback

min:   3.54 us
p50:   6.50 us
p90:   8.29 us
p99:   11.92 us
p99.9: 18.33 us
max:   56.25 us

### UDP Loopback
min:   10.79 us
p50:   16.88 us
p90:   19.21 us
p99:   29.08 us
p99.9: 50.58 us
max:   112.21 us

sysctl net.inet.udp.maxdgram
net.inet.udp.maxdgram: 9216
Running udp, 16384 bytes...
send failed: Message too long

### Comparison of all three
![Image](results/images/median_msg_sizes.png)
![Image](results/images/tail_latencies_msg_sizes.png)

### UNIX Domain Cutoff (8KiB)
size  p50_us  p99_us  client_send_avg  client_recv_avg  server_send_avg  server_recv_avg
8191  5.58    23.46   1.000            1.000            1.000            1.000
8192  5.62    13.42   1.000            1.000            1.000            1.000
8193  16.88   28.21   1.000            2.000            1.000            2.000
8200  16.96   62.42   1.000            2.000            1.000            2.000
8256  16.83   28.62   1.000            2.000            1.000            2.000
8448  16.88   29.46   1.000            2.000            1.000            2.000
8704  16.88   28.00   1.000            2.000            1.000            2.000
8960  17.00   28.88   1.000            2.000            1.000            2.000
9216  16.83   33.25   1.000            2.000            1.000            2.000

Apple's XNU source for Unix Domain Sockets specifies that the default stream socket buffer size is explicitly 8192.
So when there's more than 8KiB, send() blocks internally.

```shell
(.venv) Celeste-2023-MacBook-Pro:latency_project celestevandokkum$ sysctl net.local.stream.sendspace
net.local.stream.sendspace: 8192
(.venv) Celeste-2023-MacBook-Pro:latency_project celestevandokkum$ sysctl net.local.stream.recvspace
net.local.stream.recvspace: 8192
(.venv) Celeste-2023-MacBook-Pro:latency_project celestevandokkum$ 
```
