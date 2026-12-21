# Copyright 2026 Timothy Place
"""Generate the sweep. Keep aligned limiter output for the load models."""
import os
from rx import study

if __name__ == '__main__':
    os.environ['RX_CACHE'] = 'outputs'
    for hop in (160, 80):
        study(h=hop)
