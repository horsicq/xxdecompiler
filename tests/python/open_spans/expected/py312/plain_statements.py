# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Whole unprotected statements in front of, between and behind protected ones.'
def parse_width(text, limit):
    if not text.isascii() or not text.isdigit():
        limit.reject(text)
    try:
        width = int(text)
    except ValueError:
        limit.reject(text)
    if not 0 <= width <= limit.top:
        limit.reject(text)
    return width
def single_item(items, fallback=None, error=None):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 18; 170 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + iter)
    # 000012  LOAD_FAST 0 (items)
    # 000014  CALL 1
    # 000022  STORE_FAST 3 (cursor)
    # 000024  LOAD_GLOBAL 3 (NULL + next)
    # 000034  LOAD_FAST 3 (cursor)
    # 000036  LOAD_FAST 1 (fallback)
    # 000038  CALL 2
    # 000046  STORE_FAST 4 (first)
    # 000048  NOP
    # 000050  LOAD_GLOBAL 3 (NULL + next)
    # 000060  LOAD_FAST 3 (cursor)
    # 000062  CALL 1
    # 000070  STORE_FAST 5 (second)
    # 000072  LOAD_CONST 1 (expected one item, got {!r} and {!r})
    # 000074  LOAD_ATTR 5 (NULL|self + format)
    # 000094  LOAD_FAST 4 (first)
    # 000096  LOAD_FAST 5 (second)
    # 000098  CALL 2
    # 000106  STORE_FAST 6 (note)
    # 000108  LOAD_FAST 2 (error)
    # 000110  COPY 1
    # 000112  POP_JUMP_IF_TRUE 11 (to 136)
    # 000114  POP_TOP
    # 000116  LOAD_GLOBAL 7 (NULL + ValueError)
    # 000126  LOAD_FAST 6 (note)
    # 000128  CALL 1
    # 000136  RAISE_VARARGS 1
    # 000138  PUSH_EXC_INFO
    # 000140  LOAD_GLOBAL 8 (StopIteration)
    # 000150  CHECK_EXC_MATCH
    # 000152  POP_JUMP_IF_FALSE 4 (to 162)
    # 000154  POP_TOP
    # 000156  POP_EXCEPT
    # 000158  LOAD_FAST 4 (first)
    # 000160  RETURN_VALUE
    # 000162  RERAISE 0
    # 000164  COPY 3
    # 000166  POP_EXCEPT
    # 000168  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 99 0b 41 05 00 c1 05 09 41 12 03 c1 11 01 41 12
    # exception bytes +16: 03
def step_until(shell, argument):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 31; 248 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (argument)
    # 000004  POP_JUMP_IF_FALSE 55 (to 116)
    # 000006  NOP
    # 000008  LOAD_GLOBAL 1 (NULL + int)
    # 000018  LOAD_FAST 1 (argument)
    # 000020  CALL 1
    # 000028  STORE_FAST 2 (line)
    # 000030  LOAD_FAST 2 (line)
    # 000032  LOAD_FAST 0 (shell)
    # 000034  LOAD_ATTR 6 (frame)
    # 000054  LOAD_ATTR 8 (line)
    # 000074  COMPARE_OP 26 (<=)
    # 000078  POP_JUMP_IF_FALSE 20 (to 120)
    # 000080  LOAD_FAST 0 (shell)
    # 000082  LOAD_ATTR 5 (NULL|self + complain)
    # 000102  LOAD_CONST 2 (line is behind the current one)
    # 000104  CALL 1
    # 000112  POP_TOP
    # 000114  RETURN_CONST 0 (None)
    # 000116  LOAD_CONST 0 (None)
    # 000118  STORE_FAST 2 (line)
    # 000120  LOAD_FAST 0 (shell)
    # 000122  LOAD_ATTR 11 (NULL|self + run_until)
    # 000142  LOAD_FAST 0 (shell)
    # 000144  LOAD_ATTR 6 (frame)
    # 000164  LOAD_FAST 2 (line)
    # 000166  CALL 2
    # 000174  POP_TOP
    # 000176  RETURN_CONST 3 (1)
    # 000178  PUSH_EXC_INFO
    # 000180  LOAD_GLOBAL 2 (ValueError)
    # 000190  CHECK_EXC_MATCH
    # 000192  POP_JUMP_IF_FALSE 23 (to 240)
    # 000194  POP_TOP
    # 000196  LOAD_FAST 0 (shell)
    # 000198  LOAD_ATTR 5 (NULL|self + complain)
    # 000218  LOAD_CONST 1 (bad argument: %r)
    # 000220  LOAD_FAST 1 (argument)
    # 000222  BINARY_OP 6 (%)
    # 000226  CALL 1
    # 000234  POP_TOP
    # 000236  POP_EXCEPT
    # 000238  RETURN_CONST 0 (None)
    # 000240  RERAISE 0
    # 000242  COPY 3
    # 000244  POP_EXCEPT
    # 000246  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 84 0b 41 19 00 c1 19 1d 41 39 03 c1 38 01 41 39
    # exception bytes +16: 03
def probe_stack(net, family, kind):
    if not net.has_six or (not hasattr(net, 'PROTO_SIX') or not hasattr(net, 'ONLY_SIX')):
        return False
    try:
        sock = net.open(family, kind)
        sock.configure(net.PROTO_SIX, net.ONLY_SIX, 0)
    except net.error:
        return False
    else:
        return True
def build_value(stack, factory, arguments):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 58; 234 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (arguments)
    # 000004  POP_JUMP_IF_TRUE 28 (to 62)
    # 000006  LOAD_GLOBAL 1 (NULL + isinstance)
    # 000016  LOAD_FAST 1 (factory)
    # 000018  LOAD_GLOBAL 2 (type)
    # 000028  CALL 2
    # 000036  POP_JUMP_IF_FALSE 12 (to 62)
    # 000038  LOAD_GLOBAL 5 (NULL + hasattr)
    # 000048  LOAD_FAST 1 (factory)
    # 000050  LOAD_CONST 1 (initial_arguments)
    # 000052  CALL 2
    # 000060  POP_JUMP_IF_FALSE 7 (to 76)
    # 000062  NOP
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST 1 (factory)
    # 000068  LOAD_FAST 2 (arguments)
    # 000070  CALL_FUNCTION_EX 0
    # 000072  STORE_FAST 3 (value)
    # 000074  JUMP_FORWARD 17 (to 110)
    # 000076  LOAD_FAST 1 (factory)
    # 000078  LOAD_ATTR 11 (NULL|self + __new__)
    # 000098  LOAD_FAST 1 (factory)
    # 000100  CALL 1
    # 000108  STORE_FAST 3 (value)
    # 000110  LOAD_FAST 0 (stack)
    # 000112  LOAD_ATTR 13 (NULL|self + append)
    # 000132  LOAD_FAST 3 (value)
    # 000134  CALL 1
    # 000142  POP_TOP
    # 000144  RETURN_CONST 0 (None)
    # 000146  PUSH_EXC_INFO
    # 000148  LOAD_GLOBAL 6 (TypeError)
    # 000158  CHECK_EXC_MATCH
    # 000160  POP_JUMP_IF_FALSE 32 (to 226)
    # 000162  STORE_FAST 4 (problem)
    # 000164  LOAD_GLOBAL 7 (NULL + TypeError)
    # 000174  LOAD_CONST 2 (constructor )
    # 000176  LOAD_FAST 1 (factory)
    # 000178  LOAD_ATTR 8 (__name__)
    # 000198  FORMAT_VALUE 1 (str)
    # 000200  LOAD_CONST 3 ( failed: )
    # 000202  LOAD_FAST 4 (problem)
    # 000204  FORMAT_VALUE 1 (str)
    # 000206  BUILD_STRING 4
    # 000208  CALL 1
    # 000216  RAISE_VARARGS 1
    # 000218  LOAD_CONST 0 (None)
    # 000220  STORE_FAST 4 (problem)
    # 000222  DELETE_FAST 4 (problem)
    # 000224  RERAISE 1
    # 000226  RERAISE 0
    # 000228  COPY 3
    # 000230  POP_EXCEPT
    # 000232  RERAISE 1
    # exception table: 23 encoded bytes (validated)
    # exception bytes +0: a0 05 41 09 00 c1 09 09 41 32 03 c1 12 1b 41 2d
    # exception bytes +16: 03 c1 2d 05 41 32 03
def drain(codec, data, limit):
    chunks = []
    while True:
        worker = codec.worker(limit)
        try:
            chunk = worker.feed(data)
        except codec.Error:
            if chunks:
                break
            raise
        chunks.append(chunk)
        if not worker.done:
            raise codec.Error('input ended early')
        data = worker.rest
        if not data:
            break
    return b''.join(chunks)
def freeze(node, marker):
    node.frozen = True
    for name in dir(node):
        try:
            child = getattr(node, name)
        except AttributeError:
            continue
        if not isinstance(child, marker):
            continue
        if isinstance(child.children.get(name), marker.State):
            continue
        if child.parent is node:
            freeze(child, marker)
def first_address(output, heading, parse, universal):
    if output is None:
        return None
    words = output.readline().rstrip().split()
    try:
        column = words.index(heading)
    except ValueError:
        return None
    local = None
    for line in output:
        cells = line.rstrip().split()
        try:
            cell = cells[column]
        except IndexError:
            continue
        address = parse(cell)
        if address is None:
            continue
        if universal(address):
            return address
        if local is not None:
            continue
        local = address
    return local
def resolve(path, load, default):
    parts = [part for part in path.split('.') if part]
    module, count = None, 0
    while count < len(parts):
        candidate = load('.'.join(parts[:count + 1]))
        if candidate:
            module, count = candidate, count + 1
        else:
            break
    if module:
        target = module
    else:
        target = default
    for part in parts[count:]:
        try:
            target = getattr(target, part)
        except AttributeError:
            return None
    return target
def fill_missing(cls, table, base):
    roots = {name for name in table if getattr(cls, name, None) is not getattr(base, name, None)}
    if not roots:
        raise ValueError('nothing to derive from')
    root = max(roots)
    for (name, function) in table[root]:
        if name not in roots:
            function.__name__ = name
            setattr(cls, name, function)
    return cls
def retry_tail(job, log):
    try:
        job.start()
    except OSError:
        log.failed(job)
    if not 0 <= job.count <= job.limit:
        log.first(job)
        log.second(job)
    return job
