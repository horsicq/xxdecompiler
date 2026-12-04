def outer(value):
    type Alias[T] = tuple[T, value]
    def inner[U: Alias[int]](arg: U) -> U:
        return arg
    return inner
