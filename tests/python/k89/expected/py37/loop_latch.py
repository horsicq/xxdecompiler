'K89: an if/else that ends a loop body; a nested arm\'s exit reaches the loop\x0alatch one hop early (3.6-3.9 peephole threading).'
def scan(items, check, log, deep, flat):
    for item in items:
        if check(item):
            log(1)
            if deep or flat:
                log(2)
            else:
                log(3)
        else:
            log(4)
            try:
                log(item)
            except OSError:
                log(5)
    return None
def scan_plain(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            log(4)
    return None
def scan_nested_loop(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            for part in item:
                log(part)
    return None
def poll(queue, check, log, deep):
    while queue:
        if check(queue):
            if deep:
                log(2)
        else:
            while deep:
                log(deep)
    return None
def scan_handler(items, check, log, deep):
    for item in items:
        if check(item):
            if deep:
                log(2)
            else:
                log(3)
        else:
            try:
                log(item)
            except (OSError, ValueError):
                log(5)
    return None
def scan_any(items, check, log, deep, flat):
    for item in items:
        if check(item):
            if deep or flat:
                log(2)
        else:
            try:
                log(item)
            except OSError:
                log(5)
    return None
