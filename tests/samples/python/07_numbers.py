# 07_numbers.py
# How Python prints numbers (10.0, 1e+16, 1e-05), variables created inside a block, and
# an exit code.
import sys

whole = 10.0
big = 12345678901234567.0
small = 0.00001
third = 1 / 3
print(whole, big, small, third)
print(-0.0, 7 / 2, 7 // 2, -7 / 2, -7 // 2, 7 % -3)

if third > 0.3:
    found = "yes"
else:
    found = "no"
print("found:", found)

steps = 0
while steps < 3:
    last = steps * 10
    steps += 1
print("last:", last)

done = third > 0.2
if done:
    sys.exit(3)
print("not reached")
