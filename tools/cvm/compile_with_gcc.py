#!/usr/bin/env python3
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
RUNTIME_SOURCE = ROOT / "src/cvm/tinycc_compiler.cpp"


def engine_runtime():
    source = RUNTIME_SOURCE.read_text()
    _, marker, body = source.partition('const char runtime[] = R"c(')
    if not marker:
        raise RuntimeError(f"Could not find embedded guest runtime in {RUNTIME_SOURCE}")
    runtime, marker, _ = body.partition(')c";')
    if not marker:
        raise RuntimeError(f"Could not read embedded guest runtime in {RUNTIME_SOURCE}")
    return runtime


def main():
    parser = argparse.ArgumentParser(
        description="Compile a C source file to an engine-loadable .mvm with RISC-V GCC."
    )
    parser.add_argument("source", type=Path)
    parser.add_argument("-o", "--output", type=Path)
    parser.add_argument("--gcc", default=os.environ.get(
        "RISCV_GCC", "riscv64-linux-gnu-gcc"
    ), help="RISC-V GCC executable (or set RISCV_GCC)")
    parser.add_argument("-I", "--include", action="append", type=Path, default=[],
                        help="additional guest-header include directory")
    args = parser.parse_args()

    compiler = shutil.which(args.gcc)
    if not compiler:
        print(f"RISC-V GCC not found: {args.gcc}", file=sys.stderr)
        return 2

    source = args.source.resolve()
    if not source.is_file():
        print(f"Source file not found: {source}", file=sys.stderr)
        return 2
    output = (args.output or source.with_suffix(".mvm")).resolve()
    include_dirs = [ROOT / "res/cvm", ROOT.parent / "afterworld/data/cvm"]
    include_dirs.extend(path.resolve() for path in args.include)

    try:
        runtime = engine_runtime()
        with tempfile.TemporaryDirectory(prefix="modengine-gcc-cvm-") as temp_dir:
            runtime_path = Path(temp_dir) / "guest_runtime.c"
            runtime_path.write_text(runtime)
            command = [
                compiler,
                "-std=gnu11",
                "-O0",
                "-march=rv64gc",
                "-mabi=lp64d",
                "-ffreestanding",
                "-fno-builtin",
                "-static",
                "-nostdlib",
                "-nostartfiles",
                *[f"-I{path}" for path in include_dirs],
                str(runtime_path),
                str(source),
                "-lgcc",
                "-Wl,-e,_start",
                "-o",
                str(output),
            ]
            subprocess.run(command, check=True)
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"GCC compilation failed: {error}", file=sys.stderr)
        return 1

    print(f"Compiled RISC-V VM program: {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
