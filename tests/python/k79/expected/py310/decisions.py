'K79 round 2 fixtures: decisions beside a loop that contains protected code.\x0a\x0aEvery function has one of the loop shapes K79 admits and, in front of it, a\x0adecision whose single-jump edits the reducers print as another statement\x0anest: a boolean chain with an else arm, a membership test in a chain, a\x0athree-term boolean value, a conditional in front of an inline try statement.\x0aCompile only: never imported or executed.'
def route_pairs(conn, strict, quiet, log):
    if strict and quiet:
        log(1)
    else:
        log(2)
    while 1:
        try:
            item = conn.recv()
        except OSError:
            continue
        conn.send(item)
def filter_members(conn, key, table, ready, log):
    if key in table and ready:
        log(key)
    while True:
        try:
            item = conn.recv()
        except OSError:
            continue
        conn.send(item)
def collect_known(items, names, strict, log):
    if strict and names:
        log(1)
    else:
        log(2)
    for item in items:
        try:
            value = item.read()
        except OSError:
            continue
        log(value)
    return None
def pick_default(items, first, second, third, log):
    chosen = first or (second or third)
    log(chosen)
    for item in items:
        try:
            value = item.read()
        except OSError:
            continue
        log(value)
    return None
def read_then_scan(source, items, flag, log):
    if flag:
        log(0)
    try:
        head = source.head
    except AttributeError:
        pass
    else:
        if head is not None:
            log(head)
    for item in items:
        try:
            value = item.read()
        except OSError:
            continue
        log(value)
    return None
def drain_checked(node, low, high, log):
    if low < high and node is not None:
        log(low)
    elif low == high:
        log(high)
    while node is not None:
        try:
            node.close()
        except OSError:
            pass
        node = node.next
def skip_pairs(conn, rows, wanted, strict, log):
    for row in rows:
        if wanted and strict:
            continue
        log(row)
    while True:
        try:
            item = conn.recv()
        except OSError:
            continue
        conn.send(item)
def drain_then_report(node, loud, verbose, log):
    while node is not None:
        try:
            node.close()
        except OSError:
            pass
        node = node.next
    if loud:
        if verbose:
            log(1)
        else:
            log(2)
        log(3)
        return None
    return None
