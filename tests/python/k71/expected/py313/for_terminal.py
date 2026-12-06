def first_result(items, action):
    for item in items:
        try:
            value = action(item)
        except LookupError:
            continue
        return value
