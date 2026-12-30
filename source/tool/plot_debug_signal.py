#!/usr/bin/env python3

# Copyright (c) 2021 radio core authors
#
# SPDX-License-Identifier: MIT-0

"""
Visualize signal written by a signal debugging tools such as the
radio_core::signal::DebugWriter C++ class.
"""

import argparse
import sys

from module import signal_reader, windowed_plot


def create_argument_parser() -> argparse.ArgumentParser:
    """
    Create parser of command line arguments

    The parser will be configured to recognize all command line arguments, but
    no actual parsing will happen in this function.
    """

    parser = argparse.ArgumentParser(description="Histogram plotter")

    parser.add_argument(
        "input",
        nargs="?",
        type=argparse.FileType("r"),
        default=sys.stdin,
        help="File with values to read signals from (empty to read from STDIN)",
    )

    windowed_plot.Options.configure_argument_parser(parser)

    return parser


def main() -> None:
    parser = create_argument_parser()

    args = parser.parse_args()

    signals = signal_reader.read_debug_signals_from_file(args.input)
    options = windowed_plot.Options.create_from_parser_arguments(args)
    plot = windowed_plot.Plot(options)

    for sig in signals:
        plot.plot_signal(sig)

    plot.show()


if __name__ == "__main__":
    main()
