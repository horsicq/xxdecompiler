def first_success(items, action):
    result = None
    for item in items:
        try:
            result = action(item)
        except LookupError:
            continue
        break
    else:
        return result
    return result
