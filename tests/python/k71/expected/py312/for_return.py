def first_ready(items, action):
    for item in items:
        try:
            value = action(item)
        except LookupError:
            continue
        if not value:
            continue
        return value
