def identity[T](value: T) -> T:
    return value
def bounded[T: Base, U: (str, bytes)](value: T, other: U) -> T:
    return value
def variadic[*Ts, **P](value: tuple[*Ts,], f: Callable[P, int]) -> tuple[*Ts,]:
    return value
