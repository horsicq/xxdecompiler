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
    # CPython 3.13, first line 14; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (folder)
    # 000004  LOAD_CONST 1 (inbox)
    # 000006  COMPARE_OP 88 (bool(==))
    # 000010  POP_JUMP_IF_TRUE 6 (to 26)
    # 000014  LOAD_FAST 1 (folder)
    # 000016  LOAD_CONST 2 (sent)
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 7 (to 40)
    # 000026  LOAD_FAST_LOAD_FAST 16 (folder, box)
    # 000028  STORE_ATTR 0 (folder)
    # 000038  RETURN_CONST 4 (None)
    # 000040  LOAD_GLOBAL 3 (ValueError + NULL)
    # 000050  LOAD_CONST 3 (folder must be 'inbox' or 'sent': %s)
    # 000052  LOAD_FAST 1 (folder)
    # 000054  BINARY_OP 6 (%)
    # 000058  CALL 1
    # 000066  RAISE_VARARGS 1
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
    # CPython 3.13, first line 37; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (window)
    # 000004  LOAD_ATTR 1 (zoom + NULL|self)
    # 000024  CALL 0
    # 000032  STORE_FAST 2 (state)
    # 000034  LOAD_FAST 2 (state)
    # 000036  POP_JUMP_IF_NOT_NONE 17 (to 74)
    # 000040  LOAD_FAST 0 (window)
    # 000042  LOAD_ATTR 3 (bell + NULL|self)
    # 000062  CALL 0
    # 000070  POP_TOP
    # 000072  RETURN_CONST 6 (break)
    # 000074  LOAD_FAST 2 (state)
    # 000076  TO_BOOL
    # 000084  POP_JUMP_IF_FALSE 2 (to 92)
    # 000088  LOAD_CONST 1 (Restore)
    # 000090  JUMP_FORWARD 1 (to 94)
    # 000092  LOAD_CONST 2 (Zoom)
    # 000094  STORE_FAST 3 (label)
    # 000096  LOAD_FAST 0 (window)
    # 000098  LOAD_ATTR 5 (relabel + NULL|self)
    # 000118  LOAD_CONST 3 (options)
    # 000120  LOAD_FAST 3 (label)
    # 000122  FORMAT_SIMPLE
    # 000124  LOAD_CONST 4 ( Height)
    # 000126  BUILD_STRING 2
    # 000128  LOAD_CONST 5 (<marshal kind 14, count 2>)
    # 000130  CALL_KW 2
    # 000132  POP_TOP
    # 000134  RETURN_CONST 6 (break)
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
