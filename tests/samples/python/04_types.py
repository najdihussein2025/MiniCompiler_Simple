# 04_types.py
# int, float, str and bool, and how Python's division differs from C's.
apples = 17
people = 5
print("true division", apples / people)
print("floor division", apples // people, "remainder", apples % people)
print("-17 // 5 =", -17 // 5, "and -17 % 5 =", -17 % 5)

average = apples / people
truncated = int(9.99)
negative = int(-9.99)
print("average", average, "truncated", truncated, negative)

tenth = 0.1
print("tenth * 3 =", tenth * 3)
price = 2.5
price *= 4
print("price", price, "half", price / 2, "floor", 7.5 // 2)

digits = "42"
parsed = int(digits) * 2
ratio = float("1.5") * 3
text = str(parsed) + "!"
print(parsed, ratio, text, str(2.0), str(True))
even = parsed % 2 == 0
print("even:", even)
