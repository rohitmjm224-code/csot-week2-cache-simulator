# Troubleshooting Guide

This document contains a few common issues I encountered while developing and testing the cache simulator.

---

## Build Errors

### CMake not found

If running:

```bash
cmake -B build
```

produces:

```text
cmake: command not found
```

install CMake and verify:

```bash
cmake --version
```

---

### Build fails after modifying source files

Delete the existing build directory and configure again:

```bash
rm -rf build
cmake -B build -DCSOT_CACHE_SIM_SRC=cache_sim.cpp
cmake --build build -j
```

---

## Runtime Errors

### Trace file cannot be opened

If the runner reports:

```text
error: cannot open trace
```

verify that the trace exists:

```bash
ls data/
```

and run:

```bash
./build/cache_sim_runner data/tiny.trace
```

from the project root directory.

---

### Empty tiny.trace file

Regenerate the trace:

```bash
python3 data/gen_trace.py --tiny --out data/tiny.trace
```

Verify:

```bash
ls -lh data/tiny.trace
```

The file should be approximately 224 bytes.

---

## Correctness Checks

Run:

```bash
./build/cache_sim_runner data/tiny.trace
```

Expected output:

```json
{
  "reads": 12,
  "writes": 2,
  "l1_hits": 3,
  "l1_misses": 11,
  "l2_hits": 1,
  "l2_misses": 10,
  "dirty_writebacks": 0
}
```

If the values differ, review the cache insertion, eviction, and hit/miss logic.

---

## Useful Commands

Rebuild project:

```bash
cmake --build build -j
```

Generate tiny trace:

```bash
python3 data/gen_trace.py --tiny --out data/tiny.trace
```

Run simulator:

```bash
./build/cache_sim_runner data/tiny.trace
```

Check Git status:

```bash
git status
```
