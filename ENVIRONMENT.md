# Measurement environment

The improved campaign was executed on Linux 6.18.35 (x86-64) with an allocated
9-core AMD EPYC 9V74 environment. Both miners are single-threaded and were
compiled with GCC 13.3.0 using `-O3 -std=gnu11 -msse4.2`.
The FPMax--DirectCAR control used OpenJDK 17 and the FPMax implementation in
SPMF 2.34; its internal and end-to-end pipeline times are reported separately.
The controlled global-MFI and class-seeded variants were compiled from the same
`MFI_CT_CAR.c` source and differ only by `-DGLOBAL_TWO_STAGE`.

External wall time and peak resident memory were collected with `perf_counter_ns`
and `wait4`, respectively. Mining time is measured inside each executable.
Every primary condition has five repetitions; deterministic rule and coverage
quantities are identical across repetitions. Chess at support 0.10 uses a
documented 180-second timeout; the run is terminated if it does not finish.

The C readers retain general input guards of 100,000 distinct item identifiers
and 1,000,000 transactions. These are dataset-capacity checks, not a maximum
pattern length: DFS prefixes and stored patterns are allocated from the actual
number of frequent items.
