def choose(items):
    for item in items:
        try:
            action(item)
        except LookupError:
            failed(item)
        else:
            success(item)
        following(item)
    return None
