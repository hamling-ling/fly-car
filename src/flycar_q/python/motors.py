"""Send wheel speeds to the sketch. Arguments are right, then left.

STS3032 path: the values are servo steps per second (see flycar.sts3032).
The servo's own speed closed loop holds them, so there is no hinge
correction and no deadband table here; the pair is passed to
setMotorSpeed unchanged and returned as sent.
"""

from __future__ import annotations

import time

from arduino.app_utils import Bridge

from flycar.sts3032 import MAX_STEPS


def send(right: int, left: int) -> tuple[int, int] | None:
    right = max(-MAX_STEPS, min(MAX_STEPS, right))
    left = max(-MAX_STEPS, min(MAX_STEPS, left))
    try:
        Bridge.call("setMotorSpeed", right, left)
    except Exception as exc:
        print(f"setMotorSpeed failed: {exc}")
        return None
    return right, left


def wait_until_bridge(attempts: int = 50, pause_s: float = 0.1) -> bool:
    """Stop the wheels, retrying while the sketch's Bridge is still coming up."""
    for _ in range(attempts):
        if send(0, 0) is not None:
            return True
        time.sleep(pause_s)
    return False
