# 06_fizzbuzz.py
line = ""
for i in range(1, 16):
    if i % 15 == 0:
        line += "FizzBuzz"
    elif i % 3 == 0:
        line += "Fizz"
    elif i % 5 == 0:
        line += "Buzz"
    else:
        line += str(i)
    if i < 15:
        line += ","
print(line)
