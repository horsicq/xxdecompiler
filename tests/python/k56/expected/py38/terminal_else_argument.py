def f(fetch, choose, left, right):
    try:
        result = fetch(left if choose else right)
    except LookupError:
        return 11
    else:
        return result
