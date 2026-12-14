def square(x: int) -> int:
    return x * x

def sum_range(f, a: int, b: int) -> int:
    return 0 if a > b else f(a) + sum_range(f, a + 1, b)

print(sum_range(square, 1, 5))
