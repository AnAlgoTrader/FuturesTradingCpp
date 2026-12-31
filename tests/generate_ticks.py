#!/usr/bin/env python3
"""Writes a random but repeatable tick stream. Usage: generate_ticks.py SEED BARS SNAPSHOT_EVERY"""
import random
import sys

seed, bars, every = (int(a) for a in sys.argv[1:4])
rng = random.Random(seed)
price, drift, start = 24000, 0, 1767000000  # price in quarter points

for bar in range(bars):
    if bar % rng.randint(6, 12) == 0:
        drift = rng.choice([-4, -2, 0, 2, 4])
    burst = rng.choice([1, 1, 1, 4])
    for i in range(rng.randint(5, 40)):
        time = start + bar * 30 + min(29, i)
        price += rng.choice([-1, 0, 0, 1]) + (drift > 0 and rng.random() < 0.2) - (drift < 0 and rng.random() < 0.2)
        spread = rng.choice([1, 1, 2, 4])
        print("Q", time, price / 4, (price + spread) / 4)
        trade = price + rng.randint(-1, spread + 1)
        size = rng.choice([1, 1, 2, 3, 5, 10, 30]) * burst
        print("T", time, trade / 4, size, int(rng.random() < 0.01))
        if rng.random() < 0.01:
            print("Q", time, 0, price / 4)      # one-sided: rejected
            print("T", time, price / 4, 0, 0)   # zero size: rejected
    if bar % every == every - 1:
        print("S", (price + 0.5) / 4)
