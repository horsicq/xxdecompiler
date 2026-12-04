def accept(action, left, right, value):
    try:
        action(1)
    except LookupError:
        if left:
            if right:
                return None
            value = action(2)
        else:
            value = action(3)
    return value
