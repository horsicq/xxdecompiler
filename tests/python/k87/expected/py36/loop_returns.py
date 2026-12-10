'K87 fixture: for loops whose body is a try statement that always returns\x0a(compile only).'
def first_ok(items):
    for item in items:
        try:
            return item.value
        except:
            return None
    return False
def first_logged(items, log):
    for item in items:
        log.append(item)
        try:
            return item.value
        except:
            return None
    log.clear()
    return None
def first_size(items):
    total = 0
    for item in items:
        try:
            return len(item)
        except:
            return -1
    return total
