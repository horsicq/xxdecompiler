# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K101 fixture: top-tested while loops whose last statement is an if that leaves the loop.'
def advance(state, step):
    while state:
        state = step(state)
        if state > 3:
            pass
            return state
    return state
def drain(queue, done):
    while queue:
        waiter = queue.pop()
        if not done(waiter):
            waiter.wake()
            break
    print(queue)
    return None
def locate(node, wanted):
    while node is not None:
        node = node.parent
        if node.key is wanted:
            return node
    return None
def require(path, load):
    module = None
    while path:
        module = load(path, module)
        if not module:
            raise ImportError('missing ' + path)
    return module
def fill(reader, size):
    data = b''
    while not reader.eof:
        chunk = reader.read(size)
        if size < len(chunk):
            data += chunk[:size]
            pass
            return data
        if chunk:
            data += chunk
            pass
            return data
    return data
def collect(items, limit, log):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 52; 176 code bytes
    # 000000  RESUME 0
    # 000002  BUILD_LIST 0
    # 000004  STORE_FAST 3 (seen)
    # 000006  LOAD_FAST_BORROW 0 (items)
    # 000008  TO_BOOL
    # 000016  POP_JUMP_IF_FALSE 76 (to 172)
    # 000020  NOT_TAKEN
    # 000022  LOAD_FAST_BORROW 0 (items)
    # 000024  LOAD_CONST 1 (-1)
    # 000026  BINARY_OP 26 ([])
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_TRUE 61 (to 172)
    # 000050  NOT_TAKEN
    # 000052  LOAD_FAST_BORROW 3 (seen)
    # 000054  LOAD_ATTR 1 (append + NULL|self)
    # 000074  LOAD_FAST_BORROW 0 (items)
    # 000076  LOAD_ATTR 3 (pop + NULL|self)
    # 000096  CALL 0
    # 000104  CALL 1
    # 000112  POP_TOP
    # 000114  LOAD_GLOBAL 5 (len + NULL)
    # 000124  LOAD_FAST_BORROW 3 (seen)
    # 000126  CALL 1
    # 000134  LOAD_FAST_BORROW 1 (limit)
    # 000136  COMPARE_OP 188 (bool(>=))
    # 000140  POP_JUMP_IF_TRUE 3 (to 150)
    # 000144  NOT_TAKEN
    # 000146  JUMP_BACKWARD 72 (to 6)
    # 000150  LOAD_FAST_BORROW 2 (log)
    # 000152  PUSH_NULL
    # 000154  LOAD_FAST_BORROW 3 (seen)
    # 000156  CALL 1
    # 000164  POP_TOP
    # 000166  NOP
    # 000168  LOAD_FAST_BORROW 3 (seen)
    # 000170  RETURN_VALUE
    # 000172  LOAD_FAST_BORROW 3 (seen)
    # 000174  RETURN_VALUE
def nested(state, step, show):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.14, first line 62; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (state)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 38 (to 92)
    # 000016  NOT_TAKEN
    # 000018  LOAD_FAST_BORROW 1 (step)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST_BORROW 0 (state)
    # 000024  CALL 1
    # 000032  STORE_FAST 0 (state)
    # 000034  LOAD_FAST_BORROW 0 (state)
    # 000036  LOAD_SMALL_INT 3
    # 000038  COMPARE_OP 148 (bool(>))
    # 000042  POP_JUMP_IF_TRUE 3 (to 52)
    # 000046  NOT_TAKEN
    # 000048  JUMP_BACKWARD 25 (to 2)
    # 000052  LOAD_FAST_BORROW 0 (state)
    # 000054  GET_ITER
    # 000056  FOR_ITER 11 (to 82)
    # 000060  STORE_FAST 3 (part)
    # 000062  LOAD_FAST_BORROW 2 (show)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST_BORROW 3 (part)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  JUMP_BACKWARD 13 (to 56)
    # 000082  END_FOR
    # 000084  POP_ITER
    # 000086  NOP
    # 000088  LOAD_FAST_BORROW 0 (state)
    # 000090  RETURN_VALUE
    # 000092  LOAD_FAST_BORROW 0 (state)
    # 000094  RETURN_VALUE
