# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_open(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        return handle
    raise OSError('nothing to open')
def first_open_none(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        return handle
    return None
def first_value(items, convert):
    for item in items:
        try:
            value = convert(item)
        except ValueError:
            value = None
        if value:
            return value
    return None
def early_exit(items, probe):
    for item in items:
        if item:
            return item
        try:
            probe(item)
        except KeyError:
            pass
    return None
def two_handlers(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        except ValueError:
            continue
        return handle
    return None
def bare_handler(names, opener):
    for name in names:
        try:
            handle = opener(name)
        except:
            continue
        return handle
    return None
def tested_return(names, opener, use):
    for name in names:
        try:
            handle = opener(name)
        except OSError:
            continue
        if handle:
            return handle
        use(handle)
    return None
def plain_return(items, probe):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 69; 54 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 14 (to 20) | 000006  STORE_FAST 2 (item) | 000008  LOAD_FAST 2 (item) | 000010  LOAD_CONST 1 (1) | 000012  BINARY_ADD | 000014  ROT_TWO | 000016  POP_TOP | 000018  RETURN_VALUE | 000020  SETUP_FINALLY 10 (to 32) | 000022  LOAD_FAST 1 (probe) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  POP_BLOCK | 000030  JUMP_FORWARD 18 (to 50) | 000032  DUP_TOP | 000034  LOAD_GLOBAL 0 (KeyError) | 000036  JUMP_IF_NOT_EXC_MATCH 48 (to 48) | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_TOP | 000044  POP_EXCEPT | 000046  JUMP_FORWARD 2 (to 50) | 000048  RERAISE | 000050  LOAD_CONST 0 (None) | 000052  RETURN_VALUE | 
def with_else(names, opener, use):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 79; 64 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 54 (to 60) | 000006  STORE_FAST 3 (name) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (opener) | 000012  LOAD_FAST 3 (name) | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 4 (handle) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 22 (to 44) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (OSError) | 000026  JUMP_IF_NOT_EXC_MATCH 42 (to 42) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  JUMP_ABSOLUTE 4 (to 4) | 000038  POP_EXCEPT | 000040  JUMP_FORWARD 10 (to 52) | 000042  RERAISE | 000044  LOAD_FAST 2 (use) | 000046  LOAD_FAST 4 (handle) | 000048  CALL_FUNCTION 1 | 000050  POP_TOP | 000052  LOAD_FAST 4 (handle) | 000054  ROT_TWO | 000056  POP_TOP | 000058  RETURN_VALUE | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
def break_handler(names, opener):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 89; 58 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 48 (to 54) | 000006  STORE_FAST 2 (name) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (opener) | 000012  LOAD_FAST 2 (name) | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 3 (handle) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 24 (to 46) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (OSError) | 000026  JUMP_IF_NOT_EXC_MATCH 44 (to 44) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 54 (to 54) | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 2 (to 46) | 000044  RERAISE | 000046  LOAD_FAST 3 (handle) | 000048  ROT_TWO | 000050  POP_TOP | 000052  RETURN_VALUE | 000054  LOAD_CONST 0 (None) | 000056  RETURN_VALUE | 
def named_handler(names, opener, log):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 98; 90 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 80 (to 86) | 000006  STORE_FAST 3 (name) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (opener) | 000012  LOAD_FAST 3 (name) | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 4 (handle) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 56 (to 78) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (OSError) | 000026  JUMP_IF_NOT_EXC_MATCH 76 (to 76) | 000028  POP_TOP | 000030  STORE_FAST 5 (exc) | 000032  POP_TOP | 000034  SETUP_FINALLY 32 (to 68) | 000036  LOAD_FAST 2 (log) | 000038  LOAD_FAST 5 (exc) | 000040  CALL_FUNCTION 1 | 000042  POP_TOP | 000044  POP_BLOCK | 000046  POP_EXCEPT | 000048  LOAD_CONST 0 (None) | 000050  STORE_FAST 5 (exc) | 000052  DELETE_FAST 5 (exc) | 000054  JUMP_ABSOLUTE 4 (to 4) | 000056  POP_BLOCK | 000058  POP_EXCEPT | 000060  LOAD_CONST 0 (None) | 000062  STORE_FAST 5 (exc) | 000064  DELETE_FAST 5 (exc) | 000066  JUMP_FORWARD 10 (to 78) | 000068  LOAD_CONST 0 (None) | 000070  STORE_FAST 5 (exc) | 000072  DELETE_FAST 5 (exc) | 000074  RERAISE | 000076  RERAISE | 000078  LOAD_FAST 4 (handle) | 000080  ROT_TWO | 000082  POP_TOP | 000084  RETURN_VALUE | 000086  LOAD_CONST 0 (None) | 000088  RETURN_VALUE | 
def with_finally(names, opener, done):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 107; 84 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 74 (to 80) | 000006  STORE_FAST 3 (name) | 000008  SETUP_FINALLY 54 (to 64) | 000010  SETUP_FINALLY 12 (to 24) | 000012  LOAD_FAST 1 (opener) | 000014  LOAD_FAST 3 (name) | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 4 (handle) | 000020  POP_BLOCK | 000022  JUMP_FORWARD 30 (to 54) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (OSError) | 000028  JUMP_IF_NOT_EXC_MATCH 52 (to 52) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  POP_BLOCK | 000040  LOAD_FAST 2 (done) | 000042  CALL_FUNCTION 0 | 000044  POP_TOP | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  POP_EXCEPT | 000050  JUMP_FORWARD 2 (to 54) | 000052  RERAISE | 000054  POP_BLOCK | 000056  LOAD_FAST 2 (done) | 000058  CALL_FUNCTION 0 | 000060  POP_TOP | 000062  JUMP_FORWARD 8 (to 72) | 000064  LOAD_FAST 2 (done) | 000066  CALL_FUNCTION 0 | 000068  POP_TOP | 000070  RERAISE | 000072  LOAD_FAST 4 (handle) | 000074  ROT_TWO | 000076  POP_TOP | 000078  RETURN_VALUE | 000080  LOAD_CONST 0 (None) | 000082  RETURN_VALUE | 
def with_block(items):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.9, first line 117; 62 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 52 (to 58) | 000006  STORE_FAST 1 (item) | 000008  LOAD_FAST 1 (item) | 000010  SETUP_WITH 16 (to 28) | 000012  POP_TOP | 000014  POP_BLOCK | 000016  LOAD_CONST 0 (None) | 000018  DUP_TOP | 000020  DUP_TOP | 000022  CALL_FUNCTION 3 | 000024  POP_TOP | 000026  JUMP_FORWARD 16 (to 44) | 000028  WITH_EXCEPT_START | 000030  POP_JUMP_IF_TRUE 34 (to 34) | 000032  RERAISE | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  POP_TOP | 000044  LOAD_FAST 1 (item) | 000046  POP_JUMP_IF_FALSE 4 (to 4) | 000048  LOAD_FAST 1 (item) | 000050  ROT_TWO | 000052  POP_TOP | 000054  RETURN_VALUE | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  LOAD_CONST 0 (None) | 000060  RETURN_VALUE | 
def handler_return(items, probe):
    for item in items:
        try:
            probe(item)
        except KeyError:
            return item
    return None
