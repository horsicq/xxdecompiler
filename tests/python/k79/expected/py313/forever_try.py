# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K79 fixture (forever_try): original examples; compiled, never executed.'
def accept_all(server, spawn):
    while True:
        try:
            link = server.listener.accept()
        except OSError:
            continue
        worker = spawn(link)
        worker.start()
def pop_live(table):
    while True:
        try:
            ref = table.data.pop()
        except KeyError:
            raise KeyError('pop from an empty table') from None
        item = ref()
        if item is not None:
            return item
def read_number(stream, parse):
    while True:
        try:
            text = stream.readline()
        except EOFError:
            return None
        except OSError:
            continue
        value = parse(text)
        if value:
            return value
        stream.skip()
def pump(queue, sink, limit):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 41; 188 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 1 (0)
    # 000004  STORE_FAST 3 (count)
    # 000006  LOAD_FAST 0 (queue)
    # 000008  GET_ITER
    # 000010  FOR_ITER 59 (to 132)
    # 000014  STORE_FAST 4 (batch)
    # 000016  NOP
    # 000018  NOP
    # 000020  LOAD_FAST 4 (batch)
    # 000022  LOAD_ATTR 1 (take + NULL|self)
    # 000042  CALL 0
    # 000050  STORE_FAST 5 (item)
    # 000052  LOAD_FAST 5 (item)
    # 000054  POP_JUMP_IF_NOT_NONE 4 (to 66)
    # 000058  LOAD_FAST 3 (count)
    # 000060  SWAP 2
    # 000062  POP_TOP
    # 000064  RETURN_VALUE
    # 000066  LOAD_FAST 1 (sink)
    # 000068  LOAD_ATTR 7 (put + NULL|self)
    # 000088  LOAD_FAST 5 (item)
    # 000090  CALL 1
    # 000098  POP_TOP
    # 000100  LOAD_FAST 3 (count)
    # 000102  LOAD_CONST 2 (1)
    # 000104  BINARY_OP 13 (+=)
    # 000108  STORE_FAST 3 (count)
    # 000110  LOAD_FAST_LOAD_FAST 50 (count, limit)
    # 000112  COMPARE_OP 148 (bool(>))
    # 000116  POP_JUMP_IF_FALSE 4 (to 128)
    # 000120  LOAD_FAST 2 (limit)
    # 000122  SWAP 2
    # 000124  POP_TOP
    # 000126  RETURN_VALUE
    # 000128  JUMP_BACKWARD 57 (to 18)
    # 000132  END_FOR
    # 000134  POP_TOP
    # 000136  RETURN_CONST 0 (None)
    # 000138  PUSH_EXC_INFO
    # 000140  LOAD_GLOBAL 2 (IndexError)
    # 000150  CHECK_EXC_MATCH
    # 000152  POP_JUMP_IF_FALSE 12 (to 180)
    # 000156  POP_TOP
    # 000158  LOAD_GLOBAL 5 (RuntimeError + NULL)
    # 000168  LOAD_FAST 3 (count)
    # 000170  CALL 1
    # 000178  RAISE_VARARGS 1
    # 000180  RERAISE 0
    # 000182  COPY 3
    # 000184  POP_EXCEPT
    # 000186  RERAISE 1
    # exception table: 11 encoded bytes (validated)
    # exception bytes +0: 8a 10 41 05 02 c1 05 16 41 1b 05
def scan_array(text, end, scan, skip):
    values = []
    while True:
        try:
            value, end = scan(text, end)
        except StopIteration as problem:
            raise ValueError(problem.value) from None
        values.append(value)
        mark = text[end:end + 1]
        end += 1
        if mark == ']':
            return values, end
        try:
            if text[end] in ' ':
                end = skip(text, end + 1)
            mark = text[end:end + 1]
        except IndexError:
            pass
        if mark == ']':
            raise ValueError(end)
def skip_blank(stream, sink):
    while True:
        try:
            line = stream.readline()
        except OSError:
            return None
        if not line:
            continue
        sink(line)
def scan_quoted(text, pos, sink):
    while True:
        try:
            char = text[pos]
        except IndexError:
            raise ValueError(pos) from None
        if char == '"':
            pos += 1
            continue
        if char == '#':
            return pos
        sink(char)
        pos += 1
