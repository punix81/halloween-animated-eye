#!/usr/bin/env python3
"""Compatibility entry point; tests compile the real Buddy Orb modules."""
import argparse
from pathlib import Path
from run import run_tests

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('arduinojson', nargs='?', type=Path)
    args = parser.parse_args()
    run_tests(args.arduinojson, ('clock', 'clock_service'))
