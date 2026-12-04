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
    # CPython 3.13, first line 18; 178 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (iter + NULL)
    # 000012  LOAD_FAST 0 (items)
    # 000014  CALL 1
    # 000022  STORE_FAST 3 (cursor)
    # 000024  LOAD_GLOBAL 3 (next + NULL)
    # 000034  LOAD_FAST_LOAD_FAST 49 (cursor, fallback)
    # 000036  CALL 2
    # 000044  STORE_FAST 4 (first)
    # 000046  NOP
    # 000048  LOAD_GLOBAL 3 (next + NULL)
    # 000058  LOAD_FAST 3 (cursor)
    # 000060  CALL 1
    # 000068  STORE_FAST 5 (second)
    # 000070  LOAD_CONST 1 (expected one item, got {!r} and {!r})
    # 000072  LOAD_ATTR 5 (format + NULL|self)
    # 000092  LOAD_FAST_LOAD_FAST 69 (first, second)
    # 000094  CALL 2
    # 000102  STORE_FAST 6 (note)
    # 000104  LOAD_FAST 2 (error)
    # 000106  COPY 1
    # 000108  TO_BOOL
    # 000116  POP_JUMP_IF_TRUE 11 (to 142)
    # 000120  POP_TOP
    # 000122  LOAD_GLOBAL 7 (ValueError + NULL)
    # 000132  LOAD_FAST 6 (note)
    # 000134  CALL 1
    # 000142  RAISE_VARARGS 1
    # 000144  PUSH_EXC_INFO
    # 000146  LOAD_GLOBAL 8 (StopIteration)
    # 000156  CHECK_EXC_MATCH
    # 000158  POP_JUMP_IF_FALSE 4 (to 170)
    # 000162  POP_TOP
    # 000164  POP_EXCEPT
    # 000166  LOAD_FAST 4 (first)
    # 000168  RETURN_VALUE
    # 000170  RERAISE 0
    # 000172  COPY 3
    # 000174  POP_EXCEPT
    # 000176  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 98 0b 41 08 00 c1 08 0a 41 16 03 c1 15 01 41 16
    # exception bytes +16: 03
def step_until(shell, argument):
    if argument:
        try:
            line = int(argument)
        except ValueError:
            shell.complain('bad argument: %r' % argument)
            return None
        if line <= shell.frame.line:
            shell.complain('line is behind the current one')
            return None
    else:
        line = None
    shell.run_until(shell.frame, line)
    return 1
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
    # CPython 3.13, first line 58; 270 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (arguments)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_TRUE 38 (to 92)
    # 000016  LOAD_GLOBAL 1 (isinstance + NULL)
    # 000026  LOAD_FAST 1 (factory)
    # 000028  LOAD_GLOBAL 2 (type)
    # 000038  CALL 2
    # 000046  TO_BOOL
    # 000054  POP_JUMP_IF_FALSE 17 (to 92)
    # 000058  LOAD_GLOBAL 5 (hasattr + NULL)
    # 000068  LOAD_FAST 1 (factory)
    # 000070  LOAD_CONST 1 (initial_arguments)
    # 000072  CALL 2
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_FALSE 7 (to 106)
    # 000092  NOP
    # 000094  LOAD_FAST 1 (factory)
    # 000096  PUSH_NULL
    # 000098  LOAD_FAST 2 (arguments)
    # 000100  CALL_FUNCTION_EX 0
    # 000102  STORE_FAST 3 (value)
    # 000104  JUMP_FORWARD 17 (to 140)
    # 000106  LOAD_FAST 1 (factory)
    # 000108  LOAD_ATTR 11 (__new__ + NULL|self)
    # 000128  LOAD_FAST 1 (factory)
    # 000130  CALL 1
    # 000138  STORE_FAST 3 (value)
    # 000140  LOAD_FAST 0 (stack)
    # 000142  LOAD_ATTR 13 (append + NULL|self)
    # 000162  LOAD_FAST 3 (value)
    # 000164  CALL 1
    # 000172  POP_TOP
    # 000174  RETURN_CONST 0 (None)
    # 000176  PUSH_EXC_INFO
    # 000178  LOAD_GLOBAL 6 (TypeError)
    # 000188  CHECK_EXC_MATCH
    # 000190  POP_JUMP_IF_FALSE 34 (to 262)
    # 000194  STORE_FAST 4 (problem)
    # 000196  LOAD_GLOBAL 7 (TypeError + NULL)
    # 000206  LOAD_CONST 2 (constructor )
    # 000208  LOAD_FAST 1 (factory)
    # 000210  LOAD_ATTR 8 (__name__)
    # 000230  CONVERT_VALUE 1 (str)
    # 000232  FORMAT_SIMPLE
    # 000234  LOAD_CONST 3 ( failed: )
    # 000236  LOAD_FAST 4 (problem)
    # 000238  CONVERT_VALUE 1 (str)
    # 000240  FORMAT_SIMPLE
    # 000242  BUILD_STRING 4
    # 000244  CALL 1
    # 000252  RAISE_VARARGS 1
    # 000254  LOAD_CONST 0 (None)
    # 000256  STORE_FAST 4 (problem)
    # 000258  DELETE_FAST 4 (problem)
    # 000260  RERAISE 1
    # 000262  RERAISE 0
    # 000264  COPY 3
    # 000266  POP_EXCEPT
    # 000268  RERAISE 1
    # exception table: 23 encoded bytes (validated)
    # exception bytes +0: af 05 41 18 00 c1 18 0a 42 04 03 c1 22 1d 41 3f
    # exception bytes +16: 03 c1 3f 05 42 04 03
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
