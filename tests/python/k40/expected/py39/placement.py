'Suites whose inaccessible compiler jump or implicit exit needs a placement proof.'
def chain_exit(kind, value):
    if kind == 'text':
        return str(value)
    if kind == 'number':
        return int(value)
    else:
        return None
def nested_else_exit(first, second):
    if first:
        if second:
            raise ValueError(second)
        return first
    else:
        first = second + 1
        if first < 0:
            raise ValueError(first)
        return first
def loop_tail_else(items, marker):
    for item in items:
        found = item.get(marker)
        if found is marker:
            continue
        if isinstance(found, tuple):
            return False
        if isinstance(found, list):
            return item
        else:
            return False
    return marker
def loop_threaded_else(queue, sink, keep):
    while queue:
        head = queue[0]
        if head == '--':
            del queue[0]
            return None
        if head[:2] == '--':
            sink.long(queue)
            continue
        if head[:1] == '-' and len(head) > 1:
            sink.short(queue)
            continue
        if keep:
            sink.append(head)
            del queue[0]
        else:
            return None
    return None
def inner_else_before_join(node, table):
    if node.kind == 1:
        return table.leaf(node)
    if node.kind == 2:
        value = node.value
        if value.isupper():
            if value not in table:
                raise KeyError(value)
            return table[value]
        else:
            if value == 'any':
                kind = None
            elif not value.startswith('_'):
                kind = getattr(table, value, None)
            return table.node(kind, value)
    elif node.value == '(':
        return table.group(node)
    assert False, node
    return None
def raise_then_return(size, data, formats):
    if size in formats:
        return formats[size]
    else:
        if not size or len(data) != size:
            raise ValueError(size)
        return tuple(data)
def flat_returns(a, b):
    if a:
        return 1
    if b:
        return 2
    return 3
