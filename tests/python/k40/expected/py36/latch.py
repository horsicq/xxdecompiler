'A test at the tail of a loop body: its false edge is threaded to the loop header.'
def for_tail(owner, names):
    for name in names:
        if name.startswith('_x_'):
            value = getattr(owner, name)
            if isinstance(value, frozenset):
                value = set(value)
            print(name, value)
    return None
def while_tail(queue, limit):
    while queue:
        item = queue.pop()
        if item < limit:
            queue.extend(item.children)
            limit -= 1
    return limit
def nested_tail(rows):
    total = 0
    for row in rows:
        for cell in row:
            if cell and cell > 0:
                total += cell
    return total
def and_tail(pairs, seen):
    for (key, value) in pairs:
        if key not in seen:
            if value is not None:
                seen[key] = value
    return seen
def tail_after_statement(lines, out):
    for line in lines:
        line = line.strip()
        if line:
            out.append(line)
    else:
        out.append('')
    return out
def tail_with_else(items):
    count = 0
    for item in items:
        if item is None:
            count += 1
            continue
        count -= 1
    return count
def or_tail(items, out):
    for item in items:
        if item.a or item.b:
            out.append(item)
    return out
def or_while(queue, out):
    while queue:
        item = queue.pop()
        if item is None or item > 3:
            out.append(item)
    return None
def and_or_tail(items, out):
    for item in items:
        if item.a and item.b or item.c:
            out.append(item)
    return None
def not_tail(items, out):
    for item in items:
        if not item.a:
            out.append(item)
    return None
def elif_tail(items, out):
    for item in items:
        if item.a:
            out.append(item)
            continue
        if item.b:
            out.append(None)
    return None
def continue_then_tail(items, out):
    for item in items:
        if item.a:
            continue
        if item.b:
            out.append(item)
    return None
