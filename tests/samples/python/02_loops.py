# 02_loops.py
# for loops over range(), while loops, nested loops and accumulators.
total = 0
for i in range(1, 11):
    total += i
print("1 + ... + 10 =", total)

n = 27
steps = 0
while n != 1:
    if n % 2 == 0:
        n = n // 2
    else:
        n = 3 * n + 1
    steps += 1
print("Collatz steps from 27:", steps)

for row in range(1, 4):
    line = ""
    for col in range(1, 5):
        line += str(row * col)
        if col < 4:
            line += " "
    print(line)

for k in range(10, 0, -3):
    print(k, end=" ")
print("lift-off")
print("the loop variable keeps its last value:", k)
