# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K94 fixture: 3.14 loops around exception-protected suites (compile only).'
def first_key(table, keys):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 7; 108 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 1 (keys)
    # 000004  GET_ITER
    # 000006  FOR_ITER 12 (to 34)
    # 000010  STORE_FAST 2 (key)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW_LOAD_FAST_BORROW 2 (table, key)
    # 000016  BINARY_OP 26 ([])
    # 000028  SWAP 2
    # 000030  POP_TOP
    # 000032  RETURN_VALUE
    # 000034  END_FOR
    # 000036  POP_ITER
    # 000038  LOAD_FAST_BORROW 0 (table)
    # 000040  LOAD_ATTR 3 (fallback + NULL|self)
    # 000060  LOAD_FAST_BORROW 1 (keys)
    # 000062  CALL 1
    # 000070  RETURN_VALUE
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_GLOBAL 0 (KeyError)
    # 000084  CHECK_EXC_MATCH
    # 000086  POP_JUMP_IF_FALSE 5 (to 100)
    # 000090  NOT_TAKEN
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  JUMP_BACKWARD 47 (to 6)
    # 000100  RERAISE 0
    # 000102  COPY 3
    # 000104  POP_EXCEPT
    # 000106  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 07 24 02 a4 0b 33 05 b2 01 33 05
def skip_bad(rows, out):
    for row in rows:
        try:
            value = int(row)
        except ValueError:
            continue
        out.append(value)
    return out
def after_listing(items, limit):
    names = [item.name for item in items]
    while len(names) > limit:
        try:
            names.pop(0)
        except IndexError:
            continue
    return names
def poll(queue, sink):
    while queue:
        try:
            item = queue.pop()
        except IndexError:
            pass
        sink.append(queue)
    return sink
def gen_poll(queue, sink):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    if False:
        yield None
    # CPython 3.14, first line 46; 110 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST_BORROW 0 (queue)
    # 000008  TO_BOOL
    # 000016  POP_JUMP_IF_FALSE 24 (to 68)
    # 000020  NOT_TAKEN
    # 000022  NOP
    # 000024  LOAD_FAST_BORROW 0 (queue)
    # 000026  LOAD_ATTR 1 (pop + NULL|self)
    # 000046  CALL 0
    # 000054  STORE_FAST 2 (item)
    # 000056  LOAD_FAST_BORROW 1 (sink)
    # 000058  YIELD_VALUE 0
    # 000060  RESUME 5
    # 000062  POP_TOP
    # 000064  JUMP_BACKWARD 31 (to 6)
    # 000068  LOAD_CONST 0 (None)
    # 000070  RETURN_VALUE
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_GLOBAL 2 (IndexError)
    # 000084  CHECK_EXC_MATCH
    # 000086  POP_JUMP_IF_FALSE 4 (to 98)
    # 000090  NOT_TAKEN
    # 000092  POP_TOP
    # 000094  POP_EXCEPT
    # 000096  JUMP_BACKWARD_NO_INTERRUPT 21 (to 56)
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # 000106  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000108  RERAISE 1
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 82 08 35 01 8c 10 24 00 9c 08 35 01 a4 0b 32 03
    # exception bytes +16: af 02 35 01 b1 01 32 03 b2 03 35 01
