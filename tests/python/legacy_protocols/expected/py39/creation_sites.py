def defaults(value=11, *, mark=True):
    (yield value)
    (yield mark)
    return None
def annotated(value: int) -> int:
    (yield value)
    return None
@decorate
def decorated(value):
    (yield value)
    return None
