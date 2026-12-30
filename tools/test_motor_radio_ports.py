"""Legacy entry point for the full actual-source MOTOR_STEP regression suite.

The old fixture tested dataIn in isolation. The new fixture retains its route,
command priority, echo and bounds checks and exercises the same source with
boot, HTTP, persistence and synchronous local/module dispatch.
"""
from test_motor_step_settings import run

if __name__ == '__main__':
    run()
