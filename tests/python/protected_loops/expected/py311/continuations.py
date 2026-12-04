def until_empty(fetch):
    while True:
        try:
            item = fetch()
        except KeyError:
            return None
        item.visit()
def until_failure(fetch, emit):
    while True:
        try:
            value = fetch()
        except LookupError:
            return 7
        emit(value)
def until_break(fetch):
    while True:
        try:
            item = fetch()
        except KeyError:
            return None
        item.visit()
