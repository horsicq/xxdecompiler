def outer(value):
    try:
        def identity[T](item: T) -> T:
            return item
        (yield identity(value))
        audit(value)
    except ValueError:
        (yield None)
