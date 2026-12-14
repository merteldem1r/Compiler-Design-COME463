def double(x: int) -> int:
    return x * 2

def apply(f, x: int) -> int:
    return f(x)

def fact(n: int) -> int:
    return 1 if n <= 1 else n * fact(n - 1)

def main():
    x = 5
    y = apply(double, x)
    print(y if y > fact(3) else fact(3))

main()
