#!/usr/bin/env python3

# Copyright (c) 2026 radio core authors
#
# SPDX-License-Identifier: MIT-0

"""
Visualize FIR kernel: both its taps and frequency response.

Typical usage:

  $ debug_filter_design ... | plot_fir.py
"""

import argparse
import sys
import matplotlib.pyplot as plt
import numpy as np

from module import signal_reader


def create_argument_parser() -> argparse.ArgumentParser:
    """
    Create parser of command line arguments

    The parser will be configured to recognize all command line arguments, but
    no actual parsing will happen in this function.
    """

    parser = argparse.ArgumentParser(description="FIR plotter")

    parser.add_argument(
        "input",
        nargs="?",
        type=argparse.FileType("r"),
        default=sys.stdin,
        help="File with values to read signals from (empty to read from STDIN)",
    )

    parser.add_argument(
        "--sample-rate",
        type=float,
        default=None,
        help="Sample rate the filter is designed for",
    )

    return parser


def main() -> None:
    parser = create_argument_parser()

    args = parser.parse_args()

    sample_rate = args.sample_rate
    signals = signal_reader.read_debug_signals_from_file(args.input)
    num_signals = len(signals)

    fig, (ax_taps, ax_resppose) = plt.subplots(
        2,
        1,
        figsize=(10, 8),
        sharex=False,
        gridspec_kw={"height_ratios": [1, 2]},
    )

    # Top: Filter tap coefficients.
    ax_taps.set_xlabel("Tap index")
    ax_taps.set_ylabel("Coefficient")
    ax_taps.grid(True, alpha=0.3)
    for i, signal in enumerate(signals):
        taps = [y for _, y in signal.samples]
        ax_taps.stem(taps, label=signal.label, linefmt=f"C{i}-", basefmt=" ")
    if num_signals > 1:
        ax_taps.legend(title="Filter taps", loc="upper right")
    elif num_signals == 1:
        ax_taps.set_title(f"FIR filter: {len(signals[0].samples)} taps")
    else:
        ax_taps.set_title(f"FIR filters")

    # Bottom: frequency response.
    ax_resppose.set_title("Frequency response")
    ax_resppose.set_ylabel("Gain (dB)")
    ax_resppose.grid(True, alpha=0.3)
    for signal in signals:
        taps = [y for _, y in signal.samples]

        sr = sample_rate if sample_rate is not None else 1.0
        freqs = np.linspace(0.0, sr / 2.0, 8192)
        n = np.arange(len(taps))
        response = np.exp(-2j * np.pi * np.outer(freqs, n) / sr) @ taps

        ax_resppose.plot(
            freqs, 20 * np.log10(np.abs(response) + 1e-12), label=signal.label
        )
    if sample_rate is not None:
        ax_resppose.set_xlabel("Frequency")
        ax_resppose.set_xlim(0.0, sample_rate / 2.0)
    else:
        ax_resppose.set_xlabel("Normalized frequency (0.5 = Nyquist)")
    if num_signals > 1:
        ax_resppose.legend(title="Frequency response", loc="upper right")

    fig.tight_layout()
    plt.show()


if __name__ == "__main__":
    main()
