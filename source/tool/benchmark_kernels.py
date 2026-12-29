#!/usr/bin/env python3

# Copyright (c) 2026 radio core authors
#
# SPDX-License-Identifier: MIT-0

"""
Utility script to run all kernel benchmarks and display their timing.
Supports comparing benchmarks from different build folders.

Simple usage:
$ benchmark_kernels.py ./Build/Release/bin/benchmark

Comparison of two builds:
$ benchmark_kernels.py main=./bin.main/benchmark new=./bin.new/benchmark

The benchmark considers the first directory to be the reference, and for the
rest of directories it prints both time and a speedup compared to the reference.

On platforms that do not support half float data-type the benchmarks are
scheduled, but report time as Error.
"""

import argparse
import os
import re
import subprocess
import sys
from enum import Enum
from dataclasses import dataclass
from pathlib import Path

_AVG_TIME_PATTERN = re.compile(
    r"Avg\.\s*time\s*per\s*iteration\s*:\s*([+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?)\s*ms"
)

_CODES = {
    "red": "\033[31m",
    "green": "\033[32m",
}
_RESET = "\033[0m"
_WINDOWS_VT_ENABLED = False


class Color(Enum):
    RED = "\033[31m"
    GREEN = "\033[32m"


@dataclass
class BenchmarkSpecification:
    # Partial name of the executable to run.
    # The full one is constructed automatically by prefixing with the module
    # name, and suffixing with "_benchmark".
    exe_name_part: str

    variants: tuple[str, ...]


@dataclass
class BenchmarkDirectory:
    title: str
    path: Path


BENCHMARKS_SPECIFICATIONS = (
    BenchmarkSpecification(
        exe_name_part="abs", variants=("complex", "half_complex")
    ),
    BenchmarkSpecification(
        exe_name_part="dot",
        variants=(
            "float_float",
            "complex_float",
            "half_half",
            "half_complex_half",
        ),
    ),
    BenchmarkSpecification(
        exe_name_part="dot_flip",
        variants=(
            "float_float",
            "complex_float",
            "half_half",
            "half_complex_half",
        ),
    ),
    BenchmarkSpecification(
        exe_name_part="fast_abs", variants=("complex", "half_complex")
    ),
    BenchmarkSpecification(
        exe_name_part="fast_arg", variants=("complex", "half_complex")
    ),
    BenchmarkSpecification(
        exe_name_part="fast_int_pow", variants=("complex", "half_complex")
    ),
    BenchmarkSpecification(
        exe_name_part="horizontal_max", variants=("float", "half")
    ),
    BenchmarkSpecification(
        exe_name_part="horizontal_sum", variants=("float", "half")
    ),
    BenchmarkSpecification(
        exe_name_part="norm", variants=("complex", "half_complex")
    ),
    BenchmarkSpecification(
        exe_name_part="peak_detector", variants=("float", "half")
    ),
    BenchmarkSpecification(
        exe_name_part="power_spectral_density",
        variants=("complex", "half_complex"),
    ),
    BenchmarkSpecification(
        exe_name_part="rotator",
        variants=(
            "complex",
            # TODO(sergey): Re-enable this variant.
            # "half_complex"
        ),
    ),
)


def create_argument_parser() -> argparse.ArgumentParser:
    """
    Create parser of command line arguments

    The parser will be configured to recognize all command line arguments, but
    no actual parsing will happen in this function.
    """

    parser = argparse.ArgumentParser(description="Kernel benchmark")

    parser.add_argument(
        "directories",
        nargs="+",
        metavar="[TITLE=]DIR",
        help=(
            "Directory that contains kernel benchmark executables, "
            "optionally prefixed with 'TITLE='"
        ),
    )

    return parser


def parse_directories_argument(spec: str) -> BenchmarkDirectory:
    """
    Parse directory specification provided by the command line
    Supports optional human-readable title provided for the directory by
    prefixing the directory path with "TITLE="
    """
    if "=" in spec:
        title, raw_path = spec.split("=", 1)
        path = Path(raw_path)
        return BenchmarkDirectory(title=title or path.name, path=path)

    path = Path(spec)
    return BenchmarkDirectory(title=path.name, path=path)


def get_longest_benchmark_name_length() -> int:
    max_len = 0
    for benchmark_spec in BENCHMARKS_SPECIFICATIONS:
        max_len = max(max_len, len(benchmark_spec.exe_name_part))
    return max_len


def get_longest_benchmark_variant_name_length() -> int:
    max_len = 0
    for benchmark_spec in BENCHMARKS_SPECIFICATIONS:
        for variant in benchmark_spec.variants:
            max_len = max(max_len, len(variant))
    return max_len


def run_benchmark_and_get_time_ms(
    bench_spec: BenchmarkSpecification,
    bench_dir: BenchmarkDirectory,
    variant: str,
) -> float | None:
    """
    Run given benchmark with given variant, return kernel time execution in
    milliseconds.

    Note that the benchmark executable might be doing multiple rounds of kernel
    execution.
    """

    exe_name = f"radio_core_math_kernel_{bench_spec.exe_name_part}_benchmark"
    if os.name == "nt":
        exe_name += ".exe"

    exe_filepath = bench_dir.path / exe_name
    if not exe_filepath.exists():
        raise ValueError(f"Executable file not found: {exe_filepath}")

    command = [str(exe_filepath), variant]
    output = subprocess.check_output(command, stderr=subprocess.PIPE)
    for line in output.decode().splitlines():
        match = _AVG_TIME_PATTERN.search(line)
        if match:
            return float(match.group(1))

    return None


def run_benchmark_and_get_time_averaged_ms(
    bench_spec: BenchmarkSpecification,
    bench_dir: BenchmarkDirectory,
    variant: str,
) -> float | None:
    """
    Run given benchmark with given variant multiple times, return average kernel
    time execution in milliseconds.
    """

    # TODO(sergey): Make the number of runs configurable.
    num_runs = 5

    total_time_ms = 0.0

    for _ in range(num_runs):
        current_time = run_benchmark_and_get_time_ms(
            bench_spec, bench_dir, variant
        )
        if current_time is None:
            return None

        total_time_ms += current_time

    return total_time_ms / num_runs


def _enable_windows_ansi() -> bool:
    global _WINDOWS_VT_ENABLED
    if os.name != "nt":
        return True
    if _WINDOWS_VT_ENABLED:
        return True
    try:
        import ctypes

        windll = getattr(ctypes, "windll", None)
        if windll is None:
            return False
        kernel32 = windll.kernel32
        handle = kernel32.GetStdHandle(-11)  # STD_OUTPUT_HANDLE
        mode = ctypes.c_ulong()
        if not kernel32.GetConsoleMode(handle, ctypes.byref(mode)):
            return False
        ENABLE_VIRTUAL_TERMINAL_PROCESSING = 0x0004
        if mode.value & ENABLE_VIRTUAL_TERMINAL_PROCESSING:
            _WINDOWS_VT_ENABLED = True
            return True
        if kernel32.SetConsoleMode(
            handle, mode.value | ENABLE_VIRTUAL_TERMINAL_PROCESSING
        ):
            _WINDOWS_VT_ENABLED = True
            return True
        return False
    except Exception:
        return False


def _should_use_color(stream=sys.stdout) -> bool:
    # Matches Git's auto rule (TTY check) plus common no-color conventions.
    if os.environ.get("NO_COLOR"):
        return False
    if os.environ.get("TERM") == "dumb":
        return False
    if not hasattr(stream, "isatty") or not stream.isatty():
        return False
    return _enable_windows_ansi()


def colored(
    text: str,
    color: Color | None = None,
    *,
    force_color: bool | None = None,
) -> str:
    if color is None:
        return text

    use_color = _should_use_color() if force_color is None else force_color
    if not use_color:
        return text
    return f"{color.value}{text}{_RESET}"


def main() -> None:
    parser = create_argument_parser()

    args = parser.parse_args()
    benchmark_directories = [
        parse_directories_argument(raw) for raw in args.directories
    ]

    max_name_length = max(get_longest_benchmark_name_length(), 6)
    max_variant_length = max(get_longest_benchmark_variant_name_length(), 7)
    max_dir_title = max(
        [len(bench_dir.title) for bench_dir in benchmark_directories] + [24]
    )

    sys.stdout.write(f"| Kernel{' ' * (max_name_length - 6)} ")
    sys.stdout.write(f"| Variant{' ' * (max_variant_length - 7)} ")
    for bench_dir in benchmark_directories:
        sys.stdout.write(
            f"| {bench_dir.title}{' ' * (max_dir_title - len(bench_dir.title))} "
        )
    sys.stdout.write(f"|\n")

    sys.stdout.write(f"|-{'-' * (max_name_length)}-")
    sys.stdout.write(f"|-{'-' * (max_variant_length)}-")
    for _ in benchmark_directories:
        sys.stdout.write(f"|-{'-' * max_dir_title}-")
    sys.stdout.write(f"|\n")
    sys.stdout.flush()

    for benchmark_spec in BENCHMARKS_SPECIFICATIONS:
        exe_name = (
            f"radio_core_math_kernel_{benchmark_spec.exe_name_part}_benchmark"
        )

        name_padding = " " * (
            max_name_length - len(benchmark_spec.exe_name_part)
        )

        for variant in benchmark_spec.variants:
            variant_padding = " " * (max_variant_length - len(variant))

            sys.stdout.write(f"| {benchmark_spec.exe_name_part}{name_padding} ")
            sys.stdout.flush()

            sys.stdout.write(f"| {variant}{variant_padding} |")
            sys.stdout.flush()

            ref_time_ms = None
            for bench_dir in benchmark_directories:
                time_ms = run_benchmark_and_get_time_averaged_ms(
                    benchmark_spec, bench_dir, variant
                )

                color = None
                if time_ms is None:
                    cell_str = "Error"
                    color = Color.RED
                else:
                    cell_str = f"{time_ms:.6f} ms"

                if (
                    ref_time_ms is not None
                    and time_ms != 0
                    and time_ms is not None
                ):
                    speedup = ref_time_ms / time_ms
                    cell_str += f" ({speedup:.2f}x)"
                    if speedup < 0.99:
                        color = Color.RED
                    elif speedup > 1.01:
                        color = Color.GREEN

                cell_prefix = " " * (max_dir_title - len(cell_str))
                cell_str = colored(cell_str, color)

                sys.stdout.write(f" {cell_prefix}{cell_str} |")
                sys.stdout.flush()

                ref_time_ms = time_ms

            sys.stdout.write("\n")
            sys.stdout.flush()


if __name__ == "__main__":
    main()
