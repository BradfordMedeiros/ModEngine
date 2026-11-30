#!/usr/bin/env python3
"""Compare equivalent Python workloads with the native and VM benchmark."""

import argparse
import json
import platform
import statistics
import struct
import subprocess
import sys
import time
from pathlib import Path

MASK = 0xFFFFFFFF
FLOAT32 = struct.Struct("<f")
UNBOUNDED_ITERATION_LIMIT = 2000


def mixed(iterations):
    state = [(0x9E3779B9 ^ (i * 0x85EBCA6B & MASK)) for i in range(64)]
    total = 0
    for i in range(iterations):
        index = (i * 17) & 63
        value = state[index]
        value ^= (value << 13) & MASK
        value ^= value >> 17
        value ^= (value << 5) & MASK
        state[index] = (value + i) & MASK
        total = (total + (state[index] ^ ((i * 0x27D4EB2D) & MASK))) & MASK
    return total & 0x7FFFFFFF


def branches(iterations):
    state = 0x12345678
    total = 0
    for i in range(iterations):
        state = (state * 1664525 + 1013904223) & MASK
        choice = state >> 29
        if choice == 0:
            total += state
        elif choice == 1:
            total ^= state >> 4
        elif choice == 2:
            total -= state | 1
        elif choice == 3:
            total += state ^ i
        elif choice == 4:
            total ^= (state << 3) & MASK
        elif choice == 5:
            total += state >> 8
        elif choice == 6:
            total -= state ^ ((i << 2) & MASK)
        else:
            total ^= (state + i) & MASK
        total &= MASK
    return total & 0x7FFFFFFF


def memory(iterations):
    values = [i * 31 + 7 for i in range(2048)]
    state = 1234567
    total = 0
    for i in range(iterations):
        state = (state * 1664525 + 1013904223) & MASK
        index = (state >> 8) & 2047
        value = values[index]
        values[index] = (value + state) & MASK
        total ^= (value + i * 3) & MASK
    return total & 0x7FFFFFFF


def mixed_unbounded(iterations):
    state = [0x9E3779B9 ^ (i * 0x85EBCA6B) for i in range(64)]
    total = 0
    for i in range(iterations):
        index = (i * 17) & 63
        value = state[index]
        value ^= value << 13
        value ^= value >> 17
        value ^= value << 5
        state[index] = value + i
        total += state[index] ^ (i * 0x27D4EB2D)
    return total & 0x7FFFFFFF


def branches_unbounded(iterations):
    state = 0x12345678
    total = 0
    for i in range(iterations):
        state = state * 1664525 + 1013904223
        choice = state >> 29
        if choice == 0:
            total += state
        elif choice == 1:
            total ^= state >> 4
        elif choice == 2:
            total -= state | 1
        elif choice == 3:
            total += state ^ i
        elif choice == 4:
            total ^= state << 3
        elif choice == 5:
            total += state >> 8
        elif choice == 6:
            total -= state ^ (i << 2)
        else:
            total ^= state + i
    return total & 0x7FFFFFFF


def memory_unbounded(iterations):
    values = [i * 31 + 7 for i in range(2048)]
    state = 1234567
    total = 0
    for i in range(iterations):
        state = state * 1664525 + 1013904223
        index = (state >> 8) & 2047
        value = values[index]
        values[index] = value + state
        total ^= value + i * 3
    return total & 0x7FFFFFFF


def float32(value):
    return FLOAT32.unpack(FLOAT32.pack(value))[0]


def floating32(iterations):
    total = 0.0
    for i in range(iterations):
        x = (i & 127) * 0.125
        y = ((i * 7) & 63) * 0.0625
        total = float32(total + x * y)
        if (i & 63) == 63:
            total = float32(total * 0.5)
    return int(float32(total * 16.0))


def floating64(iterations):
    total = 0.0
    for i in range(iterations):
        x = (i & 127) * 0.125
        y = ((i * 7) & 63) * 0.0625
        total += x * y
        if (i & 63) == 63:
            total *= 0.5
    return int(total * 16.0)


WORKLOADS = {
    "mixed": mixed,
    "branches": branches,
    "memory": memory,
    "floating": floating32,
}
NATURAL_WORKLOADS = {
    "mixed": mixed_unbounded,
    "branches": branches_unbounded,
    "memory": memory_unbounded,
    "floating": floating64,
}


def bounded_number(maximum):
    def parse(value):
        if not value.isascii() or not value.isdigit() or not 1 <= int(value) <= maximum:
            raise argparse.ArgumentTypeError(f"expected an integer from 1 to {maximum}")
        return int(value)
    return parse


def default_binary():
    root = Path(__file__).resolve().parent.parent
    candidates = (root / "build-vm-benchmark/vm_benchmark",
                  root / "build/vm-benchmark/vm_benchmark")
    return next((path for path in candidates if path.is_file()), candidates[0])


def benchmark(function, iterations, samples, expected=None):
    checksum = function(iterations)
    if expected is not None and checksum != expected:
        raise RuntimeError(f"Python checksum {checksum} differs from C/VM checksum {expected}")
    times = []
    for _ in range(samples):
        start = time.perf_counter_ns()
        result = function(iterations)
        elapsed = time.perf_counter_ns() - start
        if result != checksum:
            raise RuntimeError("Python checksums differ between runs")
        times.append(elapsed)
    return checksum, statistics.median(times) / 1_000_000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=default_binary(),
                        help="path to the built vm_benchmark executable")
    parser.add_argument("--workload", choices=["all", *WORKLOADS], default="all")
    parser.add_argument("--iterations", type=bounded_number(10_000_000), default=100000)
    parser.add_argument("--samples", type=bounded_number(100), default=5)
    parser.add_argument("--fuel", type=bounded_number(1_000_000_000), default=100000)
    args = parser.parse_args()

    command = [str(args.binary.resolve()), "--json", "--workload", args.workload,
               "--iterations", str(args.iterations), "--samples", str(args.samples),
               "--fuel", str(args.fuel)]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    if result.returncode:
        raise RuntimeError(f"native/VM benchmark failed (exit {result.returncode}): "
                           f"{result.stderr.strip()}")
    results = json.loads(result.stdout)
    names = set(WORKLOADS) if args.workload == "all" else {args.workload}
    if {row["workload"] for row in results} != names or len(results) != len(names):
        raise RuntimeError("native/VM benchmark returned unexpected workloads")

    print(f"Python: {platform.python_implementation()} {platform.python_version()}")
    print(f"Native/VM build: {results[0]['build']}")
    print(f"Iterations: {args.iterations}, samples: {args.samples}")
    print("\nMedian execution time (ms):")
    print(f"{'Workload':<10} {'Native C':>12} {'VM':>12} "
          f"{'Python C-like':>15} {'Python ordinary':>16}")
    details = []
    for row in results:
        if (row["iterations"] != args.iterations or row["samples"] != args.samples
                or row["fuel"] != args.fuel):
            raise RuntimeError("native/VM benchmark returned unexpected parameters")
        name = row["workload"]
        checksum, python_ms = benchmark(WORKLOADS[name], args.iterations, args.samples,
                                        row["checksum"])
        ordinary_checksum = None
        ordinary_time = "N/A"
        if name == "floating" or args.iterations <= UNBOUNDED_ITERATION_LIMIT:
            ordinary_checksum, ordinary_ms = benchmark(NATURAL_WORKLOADS[name],
                                                         args.iterations, args.samples)
            ordinary_time = f"{ordinary_ms:.6f}"
        print(f"{name:<10} {row['native_ms']:>12.6f} {row['vm_ms']:>12.6f} "
              f"{python_ms:>15.6f} {ordinary_time:>16}")
        details.append((name, checksum, ordinary_checksum, row, python_ms))

    for name, checksum, ordinary_checksum, row, python_ms in details:
        print(f"\n{name}: C/VM/Python C-like checksum {checksum}", end="")
        if ordinary_checksum is not None:
            print(f"; ordinary Python checksum {ordinary_checksum}", end="")
        print()
        if row["native_ms"] > 0 and row["vm_ms"] > 0:
            print(f"  VM/native: {row['vm_ms'] / row['native_ms']:.2f}x; "
                  f"Python/native: {python_ms / row['native_ms']:.2f}x; "
                  f"Python/VM: {python_ms / row['vm_ms']:.2f}x")
    print("\nPython C-like emulates 32-bit integers/float32; ordinary Python uses "
          "unbounded integers/float64 and may produce different results.")
    if args.iterations > UNBOUNDED_ITERATION_LIMIT and names != {"floating"}:
        print(f"Ordinary integer workloads are skipped above {UNBOUNDED_ITERATION_LIMIT} "
              "iterations because their integers grow rapidly.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, ValueError, KeyError) as error:
        print(f"vm_benchmark_python: {error}", file=sys.stderr)
        sys.exit(1)
