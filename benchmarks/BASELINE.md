# Order Book Latency Baseline

Captured with `NanoLatencyBenchmark --samples 100000` on 2026-12-26.
Build configuration: CMake Release. Machine: Apple M4, arm64, macOS 27.3.
Compiler: Apple clang 21.0.5. Each row is a percentile over 100,000 individually
timed calls, reported in nanoseconds. Percentiles use nearest rank. Book
construction and order seeding are outside the timed region. The cancel
benchmark redirects its log output to an in-memory sink; log formatting remains
part of the measured `cancelOrder` call.

| Operation | p50 (ns) | p99 (ns) | p99.9 (ns) |
|---|---:|---:|---:|
| order_add | 42.00 | 83.00 | 958.00 |
| order_cancel | 83.00 | 125.00 | 208.00 |

Run the Release build commands in the README to reproduce or replace this
machine-specific baseline. Results are sensitive to processor, compiler, build
configuration, and system load. The per-call clock reads are included in each
sample, so interpret small latency values in light of timer overhead.
