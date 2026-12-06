def marked_result(items, action):
    for item in items:
        try:
            value = action(item)
        except LookupError:
            continue
        if value:
            return action(value)
    return None
