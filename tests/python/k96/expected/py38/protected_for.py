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
    # CPython 3.8, first line 69; 56 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 14 (to 20) | 000006  STORE_FAST 2 (item) | 000008  LOAD_FAST 2 (item) | 000010  LOAD_CONST 1 (1) | 000012  BINARY_ADD | 000014  ROT_TWO | 000016  POP_TOP | 000018  RETURN_VALUE | 000020  SETUP_FINALLY 10 (to 32) | 000022  LOAD_FAST 1 (probe) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  POP_BLOCK | 000030  JUMP_FORWARD 20 (to 52) | 000032  DUP_TOP | 000034  LOAD_GLOBAL 0 (KeyError) | 000036  COMPARE_OP 10 (exception match) | 000038  POP_JUMP_IF_FALSE 50 (to 50) | 000040  POP_TOP | 000042  POP_TOP | 000044  POP_TOP | 000046  POP_EXCEPT | 000048  JUMP_FORWARD 2 (to 52) | 000050  END_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
def with_else(names, opener, use):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 79; 66 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 56 (to 62) | 000006  STORE_FAST 3 (name) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (opener) | 000012  LOAD_FAST 3 (name) | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 4 (handle) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 24 (to 46) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (OSError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 44 (to 44) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 10 (to 54) | 000044  END_FINALLY | 000046  LOAD_FAST 2 (use) | 000048  LOAD_FAST 4 (handle) | 000050  CALL_FUNCTION 1 | 000052  POP_TOP | 000054  LOAD_FAST 4 (handle) | 000056  ROT_TWO | 000058  POP_TOP | 000060  RETURN_VALUE | 000062  LOAD_CONST 0 (None) | 000064  RETURN_VALUE | 
def break_handler(names, opener):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 89; 60 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 50 (to 56) | 000006  STORE_FAST 2 (name) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (opener) | 000012  LOAD_FAST 2 (name) | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 3 (handle) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 26 (to 48) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (OSError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 46 (to 46) | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 56 (to 56) | 000042  POP_EXCEPT | 000044  JUMP_FORWARD 2 (to 48) | 000046  END_FINALLY | 000048  LOAD_FAST 3 (handle) | 000050  ROT_TWO | 000052  POP_TOP | 000054  RETURN_VALUE | 000056  LOAD_CONST 0 (None) | 000058  RETURN_VALUE | 
def named_handler(names, opener, log):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 98; 84 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 74 (to 80) | 000006  STORE_FAST 3 (name) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_FAST 1 (opener) | 000012  LOAD_FAST 3 (name) | 000014  CALL_FUNCTION 1 | 000016  STORE_FAST 4 (handle) | 000018  POP_BLOCK | 000020  JUMP_FORWARD 50 (to 72) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (OSError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 70 (to 70) | 000030  POP_TOP | 000032  STORE_FAST 5 (exc) | 000034  POP_TOP | 000036  SETUP_FINALLY 20 (to 58) | 000038  LOAD_FAST 2 (log) | 000040  LOAD_FAST 5 (exc) | 000042  CALL_FUNCTION 1 | 000044  POP_TOP | 000046  POP_BLOCK | 000048  POP_EXCEPT | 000050  CALL_FINALLY 6 (to 58) | 000052  JUMP_ABSOLUTE 4 (to 4) | 000054  POP_BLOCK | 000056  BEGIN_FINALLY | 000058  LOAD_CONST 0 (None) | 000060  STORE_FAST 5 (exc) | 000062  DELETE_FAST 5 (exc) | 000064  END_FINALLY | 000066  POP_EXCEPT | 000068  JUMP_FORWARD 2 (to 72) | 000070  END_FINALLY | 000072  LOAD_FAST 4 (handle) | 000074  ROT_TWO | 000076  POP_TOP | 000078  RETURN_VALUE | 000080  LOAD_CONST 0 (None) | 000082  RETURN_VALUE | 
def with_finally(names, opener, done):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 107; 76 code bytes
    # 000000  LOAD_FAST 0 (names) | 000002  GET_ITER | 000004  FOR_ITER 66 (to 72) | 000006  STORE_FAST 3 (name) | 000008  SETUP_FINALLY 46 (to 56) | 000010  SETUP_FINALLY 12 (to 24) | 000012  LOAD_FAST 1 (opener) | 000014  LOAD_FAST 3 (name) | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 4 (handle) | 000020  POP_BLOCK | 000022  JUMP_FORWARD 28 (to 52) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (OSError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 50 (to 50) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_EXCEPT | 000040  POP_BLOCK | 000042  CALL_FINALLY 12 (to 56) | 000044  JUMP_ABSOLUTE 4 (to 4) | 000046  POP_EXCEPT | 000048  JUMP_FORWARD 2 (to 52) | 000050  END_FINALLY | 000052  POP_BLOCK | 000054  BEGIN_FINALLY | 000056  LOAD_FAST 2 (done) | 000058  CALL_FUNCTION 0 | 000060  POP_TOP | 000062  END_FINALLY | 000064  LOAD_FAST 4 (handle) | 000066  ROT_TWO | 000068  POP_TOP | 000070  RETURN_VALUE | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def with_block(items):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.8, first line 117; 42 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 32 (to 38) | 000006  STORE_FAST 1 (item) | 000008  LOAD_FAST 1 (item) | 000010  SETUP_WITH 6 (to 18) | 000012  POP_TOP | 000014  POP_BLOCK | 000016  BEGIN_FINALLY | 000018  WITH_CLEANUP_START | 000020  WITH_CLEANUP_FINISH | 000022  END_FINALLY | 000024  LOAD_FAST 1 (item) | 000026  POP_JUMP_IF_FALSE 4 (to 4) | 000028  LOAD_FAST 1 (item) | 000030  ROT_TWO | 000032  POP_TOP | 000034  RETURN_VALUE | 000036  JUMP_ABSOLUTE 4 (to 4) | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
def handler_return(items, probe):
    for item in items:
        try:
            probe(item)
        except KeyError:
            return item
    return None
