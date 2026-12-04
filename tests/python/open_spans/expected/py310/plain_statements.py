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
    # effectful continuation after restoring exception state is not factored
    ...
    # CPython 3.10, first line 18; 76 code bytes
    # 000000  LOAD_GLOBAL 0 (iter)
    # 000002  LOAD_FAST 0 (items)
    # 000004  CALL_FUNCTION 1
    # 000006  STORE_FAST 3 (cursor)
    # 000008  LOAD_GLOBAL 1 (next)
    # 000010  LOAD_FAST 3 (cursor)
    # 000012  LOAD_FAST 1 (fallback)
    # 000014  CALL_FUNCTION 2
    # 000016  STORE_FAST 4 (first)
    # 000018  SETUP_FINALLY 6 (to 32)
    # 000020  LOAD_GLOBAL 1 (next)
    # 000022  LOAD_FAST 3 (cursor)
    # 000024  CALL_FUNCTION 1
    # 000026  STORE_FAST 5 (second)
    # 000028  POP_BLOCK
    # 000030  JUMP_FORWARD 10 (to 52)
    # 000032  DUP_TOP
    # 000034  LOAD_GLOBAL 2 (StopIteration)
    # 000036  JUMP_IF_NOT_EXC_MATCH 25 (to 50)
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  POP_EXCEPT
    # 000046  LOAD_FAST 4 (first)
    # 000048  RETURN_VALUE
    # 000050  RERAISE 0
    # 000052  LOAD_CONST 1 (expected one item, got {!r} and {!r})
    # 000054  LOAD_METHOD 3 (format)
    # 000056  LOAD_FAST 4 (first)
    # 000058  LOAD_FAST 5 (second)
    # 000060  CALL_METHOD 2
    # 000062  STORE_FAST 6 (note)
    # 000064  LOAD_FAST 2 (error)
    # 000066  JUMP_IF_TRUE_OR_POP 37 (to 74)
    # 000068  LOAD_GLOBAL 4 (ValueError)
    # 000070  LOAD_FAST 6 (note)
    # 000072  CALL_FUNCTION 1
    # 000074  RAISE_VARARGS 1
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
    # CPython 3.10, first line 58; 104 code bytes
    # 000000  LOAD_FAST 2 (arguments)
    # 000002  POP_JUMP_IF_TRUE 12 (to 24)
    # 000004  LOAD_GLOBAL 0 (isinstance)
    # 000006  LOAD_FAST 1 (factory)
    # 000008  LOAD_GLOBAL 1 (type)
    # 000010  CALL_FUNCTION 2
    # 000012  POP_JUMP_IF_FALSE 12 (to 24)
    # 000014  LOAD_GLOBAL 2 (hasattr)
    # 000016  LOAD_FAST 1 (factory)
    # 000018  LOAD_CONST 1 (initial_arguments)
    # 000020  CALL_FUNCTION 2
    # 000022  POP_JUMP_IF_FALSE 40 (to 80)
    # 000024  SETUP_FINALLY 6 (to 38)
    # 000026  LOAD_FAST 1 (factory)
    # 000028  LOAD_FAST 2 (arguments)
    # 000030  CALL_FUNCTION_EX 0
    # 000032  STORE_FAST 3 (value)
    # 000034  POP_BLOCK
    # 000036  JUMP_FORWARD 26 (to 90)
    # 000038  DUP_TOP
    # 000040  LOAD_GLOBAL 3 (TypeError)
    # 000042  JUMP_IF_NOT_EXC_MATCH 39 (to 78)
    # 000044  POP_TOP
    # 000046  STORE_FAST 4 (problem)
    # 000048  POP_TOP
    # 000050  SETUP_FINALLY 9 (to 70)
    # 000052  LOAD_GLOBAL 3 (TypeError)
    # 000054  LOAD_CONST 2 (constructor %s failed: %s)
    # 000056  LOAD_FAST 1 (factory)
    # 000058  LOAD_ATTR 4 (__name__)
    # 000060  LOAD_FAST 4 (problem)
    # 000062  BUILD_TUPLE 2
    # 000064  BINARY_MODULO
    # 000066  CALL_FUNCTION 1
    # 000068  RAISE_VARARGS 1
    # 000070  LOAD_CONST 0 (None)
    # 000072  STORE_FAST 4 (problem)
    # 000074  DELETE_FAST 4 (problem)
    # 000076  RERAISE 1
    # 000078  RERAISE 0
    # 000080  LOAD_FAST 1 (factory)
    # 000082  LOAD_METHOD 5 (__new__)
    # 000084  LOAD_FAST 1 (factory)
    # 000086  CALL_METHOD 1
    # 000088  STORE_FAST 3 (value)
    # 000090  LOAD_FAST 0 (stack)
    # 000092  LOAD_METHOD 6 (append)
    # 000094  LOAD_FAST 3 (value)
    # 000096  CALL_METHOD 1
    # 000098  POP_TOP
    # 000100  LOAD_CONST 0 (None)
    # 000102  RETURN_VALUE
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
    return None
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
