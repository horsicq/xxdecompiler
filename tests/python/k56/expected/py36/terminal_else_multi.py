def f(fetch, value):
    try:
        result = fetch(value)
    except LookupError:
        return value
    except ValueError:
        return 13
    else:
        fetch(result)
        return result + 3
