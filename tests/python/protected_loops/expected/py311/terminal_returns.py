def first_result(items):
    for item in items:
        try:
            return item.fetch()
        except KeyError:
            continue
def first_call(items, fetch):
    for item in items:
        try:
            return fetch(item)
        except (KeyError, ValueError):
            continue
