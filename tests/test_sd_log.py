#!/usr/bin/env python3
"""Checks how tools/sd_log.py finds the end of a log."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from sd_log import HEADERS, clean_log  # noqa: E402

NEW = [HEADERS[0], "0.0,0,0,0", "1.0,0,0,0"]
OLD = "7.0,9,9,9\n8.0,9,9,9\n\n# end\n"

# Closed properly: everything after the marker is ignored.
assert clean_log("\n".join(NEW) + "\n\n# end\n\n\n" + OLD) == (NEW, True)
# First log on a new card, cut off: zeros follow.
assert clean_log("\n".join(NEW) + "\n\0\0\0") == (NEW, False)
# Cut off with an older log behind it: a damaged line, or time going backwards.
assert clean_log("\n".join(NEW) + "\n5.0,9\n" + OLD) == (NEW, False)
assert clean_log("\n".join(NEW) + "\n0.5,9,9,9\n" + OLD) == (NEW, False)
# Never used.
assert clean_log("\0" * 100) == ([], False)
print("sd_log.py OK")
