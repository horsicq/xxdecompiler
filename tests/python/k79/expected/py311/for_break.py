# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K79 fixture (for_break): original examples; compiled, never executed.'
def first_readable(names, read, fallback):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 6; 86 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 0 (None)
    # 000004  STORE_FAST 3 (data)
    # 000006  LOAD_FAST 0 (names)
    # 000008  GET_ITER
    # 000010  FOR_ITER 31 (to 74)
    # 000012  STORE_FAST 4 (name)
    # 000014  NOP
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 1 (read)
    # 000020  LOAD_FAST 4 (name)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  STORE_FAST 3 (data)
    # 000038  POP_TOP
    # 000040  JUMP_FORWARD 16 (to 74)
    # 000042  PUSH_EXC_INFO
    # 000044  LOAD_GLOBAL 0 (OSError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_FORWARD_IF_FALSE 3 (to 66)
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  JUMP_BACKWARD 28 (to 10)
    # 000066  RERAISE 0
    # 000068  COPY 3
    # 000070  POP_EXCEPT
    # 000072  RERAISE 1
    # 000074  LOAD_FAST 3 (data)
    # 000076  POP_JUMP_FORWARD_IF_TRUE 2 (to 82)
    # 000078  LOAD_FAST 2 (fallback)
    # 000080  STORE_FAST 3 (data)
    # 000082  LOAD_FAST 3 (data)
    # 000084  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 88 0b 15 02 95 0a 22 05 a1 01 22 05
def connect_any(addresses, connect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 19; 118 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 0 (None)
    # 000004  STORE_FAST 2 (link)
    # 000006  LOAD_FAST 0 (addresses)
    # 000008  GET_ITER
    # 000010  FOR_ITER 51 (to 114)
    # 000012  STORE_FAST 3 (address)
    # 000014  NOP
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 1 (connect)
    # 000020  LOAD_FAST 3 (address)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  STORE_FAST 2 (link)
    # 000038  LOAD_FAST 2 (link)
    # 000040  LOAD_METHOD 0 (verify)
    # 000062  PRECALL 0
    # 000066  CALL 0
    # 000076  POP_TOP
    # 000078  POP_TOP
    # 000080  JUMP_FORWARD 16 (to 114)
    # 000082  PUSH_EXC_INFO
    # 000084  LOAD_GLOBAL 2 (OSError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_FORWARD_IF_FALSE 3 (to 106)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  JUMP_BACKWARD 48 (to 10)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # 000114  LOAD_FAST 2 (link)
    # 000116  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 88 1f 29 02 a9 0a 36 05 b5 01 36 05
def probe(paths, opener, note):
    for path in paths:
        try:
            handle = opener(path)
            note(path)
            return handle
        except FileNotFoundError:
            continue
        except PermissionError:
            continue
    raise LookupError(paths)
