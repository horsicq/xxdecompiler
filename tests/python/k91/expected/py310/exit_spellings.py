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
    # CPython 3.10, first line 14; 38 code bytes
    # 000000  LOAD_FAST 1 (folder)
    # 000002  LOAD_CONST 1 (inbox)
    # 000004  COMPARE_OP 2 (==)
    # 000006  POP_JUMP_IF_TRUE 8 (to 16)
    # 000008  LOAD_FAST 1 (folder)
    # 000010  LOAD_CONST 2 (sent)
    # 000012  COMPARE_OP 2 (==)
    # 000014  POP_JUMP_IF_FALSE 13 (to 26)
    # 000016  LOAD_FAST 1 (folder)
    # 000018  LOAD_FAST 0 (box)
    # 000020  STORE_ATTR 0 (folder)
    # 000022  LOAD_CONST 4 (None)
    # 000024  RETURN_VALUE
    # 000026  LOAD_GLOBAL 1 (ValueError)
    # 000028  LOAD_CONST 3 (folder must be 'inbox' or 'sent': %s)
    # 000030  LOAD_FAST 1 (folder)
    # 000032  BINARY_MODULO
    # 000034  CALL_FUNCTION 1
    # 000036  RAISE_VARARGS 1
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
    # CPython 3.10, first line 37; 64 code bytes
    # 000000  LOAD_FAST 0 (window)
    # 000002  LOAD_METHOD 0 (zoom)
    # 000004  CALL_METHOD 0
    # 000006  STORE_FAST 2 (state)
    # 000008  LOAD_FAST 2 (state)
    # 000010  LOAD_CONST 0 (None)
    # 000012  IS_OP 0
    # 000014  POP_JUMP_IF_FALSE 14 (to 28)
    # 000016  LOAD_FAST 0 (window)
    # 000018  LOAD_METHOD 1 (bell)
    # 000020  CALL_METHOD 0
    # 000022  POP_TOP
    # 000024  LOAD_CONST 6 (break)
    # 000026  RETURN_VALUE
    # 000028  LOAD_FAST 2 (state)
    # 000030  POP_JUMP_IF_FALSE 18 (to 36)
    # 000032  LOAD_CONST 1 (Restore)
    # 000034  JUMP_FORWARD 1 (to 38)
    # 000036  LOAD_CONST 2 (Zoom)
    # 000038  STORE_FAST 3 (label)
    # 000040  LOAD_FAST 0 (window)
    # 000042  LOAD_ATTR 2 (relabel)
    # 000044  LOAD_CONST 3 (options)
    # 000046  LOAD_FAST 3 (label)
    # 000048  FORMAT_VALUE 0
    # 000050  LOAD_CONST 4 ( Height)
    # 000052  BUILD_STRING 2
    # 000054  LOAD_CONST 5 (<marshal kind 14, count 2>)
    # 000056  CALL_FUNCTION_KW 2
    # 000058  POP_TOP
    # 000060  LOAD_CONST 6 (break)
    # 000062  RETURN_VALUE
def set_level(handler, level=None):
    handler.level = level if level is not None else handler.parent.default.level
def set_tag(parser, amount=1):
    parser.depth += amount
    parser.tag = '' if parser.depth == 0 else 'l' + str(parser.depth)
def throttle(link):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # redirected terminal exit copies need the implicit-return spelling
    ...
    # CPython 3.10, first line 56; 88 code bytes
    # 000000  LOAD_FAST 0 (link)
    # 000002  LOAD_METHOD 0 (buffered)
    # 000004  CALL_METHOD 0
    # 000006  STORE_FAST 1 (size)
    # 000008  LOAD_FAST 1 (size)
    # 000010  LOAD_FAST 0 (link)
    # 000012  LOAD_ATTR 1 (high)
    # 000014  COMPARE_OP 5 (>=)
    # 000016  POP_JUMP_IF_FALSE 22 (to 44)
    # 000018  LOAD_FAST 0 (link)
    # 000020  LOAD_ATTR 2 (paused)
    # 000022  POP_JUMP_IF_TRUE 22 (to 44)
    # 000024  LOAD_CONST 1 (True)
    # 000026  LOAD_FAST 0 (link)
    # 000028  STORE_ATTR 2 (paused)
    # 000030  LOAD_FAST 0 (link)
    # 000032  LOAD_ATTR 3 (transport)
    # 000034  LOAD_METHOD 4 (pause)
    # 000036  CALL_METHOD 0
    # 000038  POP_TOP
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  LOAD_FAST 1 (size)
    # 000046  LOAD_FAST 0 (link)
    # 000048  LOAD_ATTR 5 (low)
    # 000050  COMPARE_OP 1 (<=)
    # 000052  POP_JUMP_IF_FALSE 40 (to 80)
    # 000054  LOAD_FAST 0 (link)
    # 000056  LOAD_ATTR 2 (paused)
    # 000058  POP_JUMP_IF_FALSE 42 (to 84)
    # 000060  LOAD_CONST 2 (False)
    # 000062  LOAD_FAST 0 (link)
    # 000064  STORE_ATTR 2 (paused)
    # 000066  LOAD_FAST 0 (link)
    # 000068  LOAD_ATTR 3 (transport)
    # 000070  LOAD_METHOD 6 (resume)
    # 000072  CALL_METHOD 0
    # 000074  POP_TOP
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
    # 000084  LOAD_CONST 0 (None)
    # 000086  RETURN_VALUE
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
    while 1:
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
