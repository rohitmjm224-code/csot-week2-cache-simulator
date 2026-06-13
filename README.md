# High-Performance Two-Level Cache Simulator (CSOT Week 2)

A C++20 implementation of the CSOT Week 2 cache simulator challenge.

## Features

* Two-level cache hierarchy simulation
* L1: 32 KiB, 8-way set associative
* L2: 256 KiB, 8-way set associative
* 64-byte cache lines
* Write-back, write-allocate policy
* Binary memory trace replay
* CMake-based build system
* Validation against provided tiny trace

## Build

```bash
cmake -B build -DCSOT_CACHE_SIM_SRC=cache_sim.cpp
cmake --build build -j
```

## Run

```bash
./build/cache_sim_runner data/tiny.trace
```

## Project Structure

* `cache_sim.cpp` – simulator implementation
* `include/cache_sim.hpp` – frozen ABI
* `CACHE_SPEC.md` – cache specification
* `harness/main.cpp` – local test runner
* `data/` – traces and reference outputs
* `samples/` – starter implementation

## Status

Current implementation passes the provided `tiny.trace` correctness test.
