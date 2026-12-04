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
    cursor = iter(items)
    first = next(cursor, fallback)
    try:
        second = next(cursor)
    except StopIteration:
        pass
    else:
        note = 'expected one item, got {!r} and {!r}'.format(first, second)
        raise error or ValueError(note)
    return first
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
    # CPython 3.11, first line 58; 270 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (arguments)
    # 000004  POP_JUMP_FORWARD_IF_TRUE 37 (to 80)
    # 000006  LOAD_GLOBAL 1 (NULL + isinstance)
    # 000018  LOAD_FAST 1 (factory)
    # 000020  LOAD_GLOBAL 2 (type)
    # 000032  PRECALL 2
    # 000036  CALL 2
    # 000046  POP_JUMP_FORWARD_IF_FALSE 16 (to 80)
    # 000048  LOAD_GLOBAL 5 (NULL + hasattr)
    # 000060  LOAD_FAST 1 (factory)
    # 000062  LOAD_CONST 1 (initial_arguments)
    # 000064  PRECALL 2
    # 000068  CALL 2
    # 000078  POP_JUMP_FORWARD_IF_FALSE 51 (to 182)
    # 000080  NOP
    # 000082  PUSH_NULL
    # 000084  LOAD_FAST 1 (factory)
    # 000086  LOAD_FAST 2 (arguments)
    # 000088  CALL_FUNCTION_EX 0
    # 000090  STORE_FAST 3 (value)
    # 000092  JUMP_FORWARD 65 (to 224)
    # 000094  PUSH_EXC_INFO
    # 000096  LOAD_GLOBAL 6 (TypeError)
    # 000108  CHECK_EXC_MATCH
    # 000110  POP_JUMP_FORWARD_IF_FALSE 31 (to 174)
    # 000112  STORE_FAST 4 (problem)
    # 000114  LOAD_GLOBAL 7 (NULL + TypeError)
    # 000126  LOAD_CONST 2 (constructor )
    # 000128  LOAD_FAST 1 (factory)
    # 000130  LOAD_ATTR 4 (__name__)
    # 000140  FORMAT_VALUE 1 (str)
    # 000142  LOAD_CONST 3 ( failed: )
    # 000144  LOAD_FAST 4 (problem)
    # 000146  FORMAT_VALUE 1 (str)
    # 000148  BUILD_STRING 4
    # 000150  PRECALL 1
    # 000154  CALL 1
    # 000164  RAISE_VARARGS 1
    # 000166  LOAD_CONST 0 (None)
    # 000168  STORE_FAST 4 (problem)
    # 000170  DELETE_FAST 4 (problem)
    # 000172  RERAISE 1
    # 000174  RERAISE 0
    # 000176  COPY 3
    # 000178  POP_EXCEPT
    # 000180  RERAISE 1
    # 000182  LOAD_FAST 1 (factory)
    # 000184  LOAD_METHOD 5 (__new__)
    # 000206  LOAD_FAST 1 (factory)
    # 000208  PRECALL 1
    # 000212  CALL 1
    # 000222  STORE_FAST 3 (value)
    # 000224  LOAD_FAST 0 (stack)
    # 000226  LOAD_METHOD 6 (append)
    # 000248  LOAD_FAST 3 (value)
    # 000250  PRECALL 1
    # 000254  CALL 1
    # 000264  POP_TOP
    # 000266  LOAD_CONST 0 (None)
    # 000268  RETURN_VALUE
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: a9 05 2f 00 af 0a 41 18 03 b9 1a 41 13 03 c1 13
    # exception bytes +16: 05 41 18 03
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
        if local is None:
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
