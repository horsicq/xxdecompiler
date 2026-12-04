def outer(value):
    def identity[T](item: T) -> T:
        return item
    (yield identity(value))
    return None
