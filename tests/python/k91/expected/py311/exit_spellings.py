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
    # CPython 3.11, first line 14; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (folder)
    # 000004  LOAD_CONST 1 (inbox)
    # 000006  COMPARE_OP 2 (==)
    # 000012  POP_JUMP_FORWARD_IF_TRUE 6 (to 26)
    # 000014  LOAD_FAST 1 (folder)
    # 000016  LOAD_CONST 2 (sent)
    # 000018  COMPARE_OP 2 (==)
    # 000024  POP_JUMP_FORWARD_IF_FALSE 9 (to 44)
    # 000026  LOAD_FAST 1 (folder)
    # 000028  LOAD_FAST 0 (box)
    # 000030  STORE_ATTR 0 (folder)
    # 000040  LOAD_CONST 4 (None)
    # 000042  RETURN_VALUE
    # 000044  LOAD_GLOBAL 3 (NULL + ValueError)
    # 000056  LOAD_CONST 3 (folder must be 'inbox' or 'sent': %s)
    # 000058  LOAD_FAST 1 (folder)
    # 000060  BINARY_OP 6 (%)
    # 000064  PRECALL 1
    # 000068  CALL 1
    # 000078  RAISE_VARARGS 1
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
    state = window.zoom()
    if state is None:
        window.bell()
    else:
        label = 'Restore' if state else 'Zoom'
        window.relabel(menu='options', label=f'''{label} Height''')
    return 'break'
def set_level(handler, level=None):
    handler.level = level if level is not None else handler.parent.default.level
def set_tag(parser, amount=1):
    parser.depth += amount
    parser.tag = '' if parser.depth == 0 else 'l' + str(parser.depth)
def throttle(link):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # redirected terminal exit copies need the implicit-return spelling
    ...
    # CPython 3.11, first line 56; 258 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (link)
    # 000004  LOAD_METHOD 0 (buffered)
    # 000026  PRECALL 0
    # 000030  CALL 0
    # 000040  STORE_FAST 1 (size)
    # 000042  LOAD_FAST 1 (size)
    # 000044  LOAD_FAST 0 (link)
    # 000046  LOAD_ATTR 1 (high)
    # 000056  COMPARE_OP 5 (>=)
    # 000062  POP_JUMP_FORWARD_IF_FALSE 41 (to 146)
    # 000064  LOAD_FAST 0 (link)
    # 000066  LOAD_ATTR 2 (paused)
    # 000076  POP_JUMP_FORWARD_IF_TRUE 34 (to 146)
    # 000078  LOAD_CONST 1 (True)
    # 000080  LOAD_FAST 0 (link)
    # 000082  STORE_ATTR 2 (paused)
    # 000092  LOAD_FAST 0 (link)
    # 000094  LOAD_ATTR 3 (transport)
    # 000104  LOAD_METHOD 4 (pause)
    # 000126  PRECALL 0
    # 000130  CALL 0
    # 000140  POP_TOP
    # 000142  LOAD_CONST 0 (None)
    # 000144  RETURN_VALUE
    # 000146  LOAD_FAST 1 (size)
    # 000148  LOAD_FAST 0 (link)
    # 000150  LOAD_ATTR 5 (low)
    # 000160  COMPARE_OP 1 (<=)
    # 000166  POP_JUMP_FORWARD_IF_FALSE 41 (to 250)
    # 000168  LOAD_FAST 0 (link)
    # 000170  LOAD_ATTR 2 (paused)
    # 000180  POP_JUMP_FORWARD_IF_FALSE 36 (to 254)
    # 000182  LOAD_CONST 2 (False)
    # 000184  LOAD_FAST 0 (link)
    # 000186  STORE_ATTR 2 (paused)
    # 000196  LOAD_FAST 0 (link)
    # 000198  LOAD_ATTR 3 (transport)
    # 000208  LOAD_METHOD 6 (resume)
    # 000230  PRECALL 0
    # 000234  CALL 0
    # 000244  POP_TOP
    # 000246  LOAD_CONST 0 (None)
    # 000248  RETURN_VALUE
    # 000250  LOAD_CONST 0 (None)
    # 000252  RETURN_VALUE
    # 000254  LOAD_CONST 0 (None)
    # 000256  RETURN_VALUE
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
