#!/usr/bin/env python3
"""Make the breathing curve table for profiles.c.

Idea: the eye does not see brightness in a straight line. A light at 50 % duty
looks much brighter than "half". The CIE 1931 lightness formula turns a
"how bright it looks" value L* (0 to 100) into "how much light is needed" Y
(0 to 1):

    Y = L* / 903.3                 if L* <= 8
    Y = ((L* + 16) / 116) ** 3     if L* >  8

For a smooth breath we want the LOOK to follow a raised cosine:
    L*(i) = 100 * (1 - cos(pi * i / 100)) / 2      for i = 0 .. 100
Then the duty we need is Y(L*(i)).  Stored as 0 .. 65535 (65535 = full peak).
The second half of the breath is the first half played backwards.
"""
import math

def cie1931(lstar):
    if lstar <= 8.0:
        return lstar / 903.3
    return ((lstar + 16.0) / 116.0) ** 3

HALF = 100
values = []
for i in range(HALF + 1):
    lstar = 100.0 * (1.0 - math.cos(math.pi * i / HALF)) / 2.0
    y = cie1931(lstar)
    values.append(int(round(y * 65535.0)))

values[0] = 0
values[HALF] = 65535

lines = []
for k in range(0, len(values), 8):
    chunk = values[k:k + 8]
    lines.append("    " + ", ".join("%5dU" % v for v in chunk))
print(",\n".join(lines))
