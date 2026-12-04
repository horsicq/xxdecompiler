def decision(a, b, c, d, left, right):
    if (a() or b()) and (c() or d()):
        left()
    else:
        right()
    return None
def ordered(a, b, c, consume):
    if a() or (b() or c()):
        consume(11)
    else:
        consume(23)
    return None
def identity(value, other):
    if value is other:
        return 17
    return 31
