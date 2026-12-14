def gcd(a: int, b: int) -> int:
    return a if b == 0 else gcd(b, a % b)

print(gcd(1071, 462))
