# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K91 fixture: statements whose small exit block the compiler copies into every jump (compile only).'
def drop_entry(table, index):
    rows = table.rows()
    if 0 <= index < len(rows):
        del rows[index]
        return None
    raise ValueError('no row at position %d' % index)
def set_folder(box, folder):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 4 before slot 3; continuation allocation order is unproven
    ...
    # CPython 3.12, first line 14; 66 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (folder)
    # 000004  LOAD_CONST 1 (inbox)
    # 000006  COMPARE_OP 40 (==)
    # 000010  POP_JUMP_IF_TRUE 5 (to 22)
    # 000012  LOAD_FAST 1 (folder)
    # 000014  LOAD_CONST 2 (sent)
    # 000016  COMPARE_OP 40 (==)
    # 000020  POP_JUMP_IF_FALSE 8 (to 38)
    # 000022  LOAD_FAST 1 (folder)
    # 000024  LOAD_FAST 0 (box)
    # 000026  STORE_ATTR 0 (folder)
    # 000036  RETURN_CONST 4 (None)
    # 000038  LOAD_GLOBAL 3 (NULL + ValueError)
    # 000048  LOAD_CONST 3 (folder must be 'inbox' or 'sent': %s)
    # 000050  LOAD_FAST 1 (folder)
    # 000052  BINARY_OP 6 (%)
    # 000056  CALL 1
    # 000064  RAISE_VARARGS 1
def ensure(path, fs):
    if not fs.exists(path):
        fs.make(path)
        return None
    if fs.is_link(path) or fs.is_file(path):
        raise ValueError('cannot create %r' % path)
    return None
def flip(viewer, line):
    if viewer.stats:
        viewer.stats.reverse()
    else:
        print('nothing is loaded', file=viewer.stream)
    return 0
def toggle(window, event=None):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # source traversal visits constant slot 6 before slot 1; continuation allocation order is unproven
    ...
    # CPython 3.12, first line 37; 130 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (window)
    # 000004  LOAD_ATTR 1 (NULL|self + zoom)
    # 000024  CALL 0
    # 000032  STORE_FAST 2 (state)
    # 000034  LOAD_FAST 2 (state)
    # 000036  POP_JUMP_IF_NOT_NONE 17 (to 72)
    # 000038  LOAD_FAST 0 (window)
    # 000040  LOAD_ATTR 3 (NULL|self + bell)
    # 000060  CALL 0
    # 000068  POP_TOP
    # 000070  RETURN_CONST 6 (break)
    # 000072  LOAD_FAST 2 (state)
    # 000074  POP_JUMP_IF_FALSE 2 (to 80)
    # 000076  LOAD_CONST 1 (Restore)
    # 000078  JUMP_FORWARD 1 (to 82)
    # 000080  LOAD_CONST 2 (Zoom)
    # 000082  STORE_FAST 3 (label)
    # 000084  LOAD_FAST 0 (window)
    # 000086  LOAD_ATTR 5 (NULL|self + relabel)
    # 000106  LOAD_CONST 3 (options)
    # 000108  LOAD_FAST 3 (label)
    # 000110  FORMAT_VALUE 0
    # 000112  LOAD_CONST 4 ( Height)
    # 000114  BUILD_STRING 2
    # 000116  KW_NAMES 5 (<marshal kind 14, count 2>)
    # 000118  CALL 2
    # 000126  POP_TOP
    # 000128  RETURN_CONST 6 (break)
def set_level(handler, level=None):
    handler.level = level if level is not None else handler.parent.default.level
def set_tag(parser, amount=1):
    parser.depth += amount
    parser.tag = '' if parser.depth == 0 else 'l' + str(parser.depth)
def throttle(link):
    size = link.buffered()
    if size >= link.high and not link.paused:
        link.paused = True
        link.transport.pause()
        return None
    if size <= link.low:
        if link.paused:
            link.paused = False
            link.transport.resume()
            return None
        return None
    return None
def explicit_returns(viewer, line):
    if viewer.stats:
        viewer.stats.reverse()
        return None
    print('nothing is loaded', file=viewer.stream)
    return 1
def two_values(queue, item):
    if item is None:
        queue.close()
        return 'closed'
    queue.put(item)
    return 'queued'
def poll(reader):
    while True:
        line = reader.get()
        if line == b'':
            raise ValueError('end of input')
        if reader.match(line):
            return line
def forever(reader, sink):
    while True:
        chunk = reader.get()
        if not chunk:
            return None
        sink.add(chunk)
