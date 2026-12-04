def implication(first, second, render):
    if not not first:
        assert render(second)
    return None
def conjunction(first, second):
    assert first and second
    return second
def guarded(content, kind):
    if content is not None:
        assert isinstance(content, kind), repr(content)
    return content
def following(value):
    return value * 41
