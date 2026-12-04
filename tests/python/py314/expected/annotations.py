def typed(value: list[int], /, *, label: str='label') -> tuple[int, str]:
    return value, label
def factory(annotation):
    def inner(value: annotation) -> annotation:
        return value
    return inner
