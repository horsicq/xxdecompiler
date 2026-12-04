def nested_return(a, b, call):
    if a:
        if b:
            return b
        call(a)
    return call
def nested_raise(a, b, call):
    if a:
        if b:
            raise ValueError(b)
        call(a)
    return call
def alternating_returns(a, b, c, call):
    if a:
        if b:
            return b
        call(a)
        return call
    if c:
        return c
    call(b)
    return call
def several_guards(a, b, c, call):
    if a:
        if b:
            return b
        if c:
            raise ValueError(c)
        call(a)
    return call
def conditional_after_guard(a, b, call):
    if a:
        if b:
            return b
        call(a)
    if b:
        return a
    return call
