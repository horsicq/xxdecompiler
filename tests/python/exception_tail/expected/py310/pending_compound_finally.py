def accept(action, first, second, value):
    try:
        action(1)
        return value
    finally:
        if first:
            if second:
                action(2)
        action(3)
