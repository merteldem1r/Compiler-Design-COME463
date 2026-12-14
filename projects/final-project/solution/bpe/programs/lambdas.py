def twice(f, x: int) -> int:
    return f(f(x))

def pick(b: bool):
    return (lambda x: x + 1) if b else (lambda x: x * 10)

def main():
    print(twice(lambda n: n * n, 3))
    print(pick(False)(7))

main()
