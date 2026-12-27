#
# Copyright (c) 2026 Marco Peereboom <marco@peereboom.us>
#
# Permission to use, copy, modify, and distribute this software for any
# purpose with or without fee is hereby granted, provided that the above
# copyright notice and this permission notice appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
# WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
# ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
# ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
# OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

"""Time limits.  A test waits for a condition, never for a fixed time."""

import os
import time

# A slow system (an emulator) needs more time: XT_TEST_SLOW=5
SLOW = float(os.environ.get("XT_TEST_SLOW", "1"))

# The limit for an event that must occur.
LIMIT = 15
# The time that a test watches for an event that must not occur.
QUIET = 1.2


def wait_for(condition, limit=LIMIT):
    """Return the first true value of condition(), or its last value."""
    end = time.monotonic() + limit * SLOW
    while True:
        value = condition()
        if value or time.monotonic() > end:
            return value
        time.sleep(0.05)


def stays(condition, seconds=QUIET):
    """Return True if condition() is true for the complete time."""
    end = time.monotonic() + seconds * SLOW
    while condition():
        if time.monotonic() > end:
            return True
        time.sleep(0.05)
    return False
