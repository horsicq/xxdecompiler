def f(value, fetch):
    def capture():
        return value
    try:
        value = fetch(value)
    except LookupError:
        return capture()
    else:
        return value
