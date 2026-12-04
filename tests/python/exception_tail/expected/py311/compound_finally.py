def accept(action, first, second):
    try:
        action(1)
    finally:
        if first:
            if second:
                action(2)
        action(3)
