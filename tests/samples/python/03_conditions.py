# 03_conditions.py
# if / elif / else, and / or / not, truth values and chained comparisons.
temperature = 23
raining = False
weekend = True

if temperature > 30:
    print("hot")
elif temperature > 20:
    print("warm")
elif temperature > 10:
    print("mild")
else:
    print("cold")

beach = weekend and not raining and temperature >= 22
print("beach day:", beach)
print("stay in:", raining or temperature < 5)

if 18 <= temperature < 25:
    print("comfortable")

name = ""
if not name:
    print("no name given")
count = 3
while count:
    print("count", count)
    count -= 1
if "apple" < "banana":
    print("strings are compared alphabetically")
