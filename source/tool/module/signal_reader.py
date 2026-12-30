#!/usr/bin/env python3

# Copyright (c) 2021 radio core authors
#
# SPDX-License-Identifier: MIT-0

import re
from typing import List, TextIO

from .signal import Signal


def read_debug_signals_from_file(input_file: TextIO) -> List[Signal]:
    """
    Read debug signals from file

    The file could be a file on disk, or sys.stdin.
    The file could contain multiple signals. In this case the order of signals in the
    return list follows the order of signals in the file.

    The signals could be saved using either radio_core::signal::DebugWriter C++ class,
    or just be a raw sequence of floating point values. For the latter, the points are
    added to a default signal.
    """

    regex = re.compile(
        r"l:(?P<label>\w+)\s+x:(?P<x>[\w\-\.]+)\s+y:(?P<y>[\w\-\.]+)"
    )

    signals: List[Signal] = []
    default_signal: Signal | None = None
    signals_lookup: dict[str, Signal] = {}

    def get_or_create_signal_for_label(label: str) -> Signal:
        sig = signals_lookup.get(label, None)
        if not sig:
            sig = Signal(label=label)
            signals.append(sig)
            signals_lookup[label] = sig
        return sig

    def parse_floats(text: str) -> list[float]:
        tokens = re.split(r"[\s,]+", text.strip())
        if not tokens or tokens == [""]:
            return []
        return [float(token) for token in tokens if token]

    for line in input_file.readlines():
        match = regex.match(line)

        if match is not None:
            # Signal follows the format of the C++ DebugWriter.
            sig = get_or_create_signal_for_label(match.group("label"))
            sig.samples.append(
                (float(match.group("x")), float(match.group("y")))
            )
            continue

        # Try to parse as a single or multiple values per line.
        try:
            floats = parse_floats(line)
        except ValueError:
            continue
        if not floats:
            continue

        if not default_signal:
            default_signal = Signal(label="signal")
            signals.append(default_signal)

        x_offset = len(default_signal.samples)
        values = [(i + x_offset, y) for i, y in enumerate(floats)]
        default_signal.samples.extend(values)

    return signals
