def lookup(container, key):
    try:
        value = container[key]
    except KeyError:
        return None
    return value
def collected(items, consume):
    for item in items:
        try:
            consume(item)
        except ValueError:
            break
        else:
            consume(None)
    return None
def protected_return(call):
    try:
        call()
    except ValueError:
        return False
    else:
        return True
def duplicate_exit(call):
    try:
        call()
    except LookupError:
        return None
    return None
