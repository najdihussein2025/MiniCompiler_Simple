# 05_input.py
# input() reads one whole line; int() and float() turn it into a number.
name = input("name: ")
age = int(input("age: "))
height = float(input("height: "))
print()
print(name, "will be", age + 1, "next year, height", height)

total = 0
count = 0
line = input()
while line != "end":
    total += int(line)
    count += 1
    line = input()
print("read", count, "numbers, sum =", total)
