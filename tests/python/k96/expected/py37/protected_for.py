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
    # legacy loop and protected block interleaving is not proven
    ...
    # CPython 3.7, first line 69; 56 code bytes
    # 000000  SETUP_LOOP 18 (to 20) | 000002  LOAD_FAST 0 (items) | 000004  GET_ITER | 000006  FOR_ITER 10 (to 18) | 000008  STORE_FAST 2 (item) | 000010  LOAD_FAST 2 (item) | 000012  LOAD_CONST 1 (1) | 000014  BINARY_ADD | 000016  RETURN_VALUE | 000018  POP_BLOCK | 000020  SETUP_EXCEPT 10 (to 32) | 000022  LOAD_FAST 1 (probe) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  POP_BLOCK | 000030  JUMP_FORWARD 20 (to 52) | 000032  DUP_TOP | 000034  LOAD_GLOBAL 0 (KeyError) | 000036  COMPARE_OP 10 (exception match) | 000038  POP_JUMP_IF_FALSE 50 (to 50) | 000040  POP_TOP | 000042  POP_TOP | 000044  POP_TOP | 000046  POP_EXCEPT | 000048  JUMP_FORWARD 2 (to 52) | 000050  END_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
def with_else(names, opener, use):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.7, first line 79; 64 code bytes
    # 000000  SETUP_LOOP 58 (to 60) | 000002  LOAD_FAST 0 (names) | 000004  GET_ITER | 000006  FOR_ITER 50 (to 58) | 000008  STORE_FAST 3 (name) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 1 (opener) | 000014  LOAD_FAST 3 (name) | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 4 (handle) | 000020  POP_BLOCK | 000022  JUMP_FORWARD 22 (to 46) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (OSError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 44 (to 44) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  CONTINUE_LOOP 6 (to 6) | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 10 (to 54) | 000044  END_FINALLY | 000046  LOAD_FAST 2 (use) | 000048  LOAD_FAST 4 (handle) | 000050  CALL_FUNCTION 1 | 000052  POP_TOP | 000054  LOAD_FAST 4 (handle) | 000056  RETURN_VALUE | 000058  POP_BLOCK | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
def break_handler(names, opener):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # legacy loop and protected block interleaving is not proven
    ...
    # CPython 3.7, first line 89; 56 code bytes
    # 000000  SETUP_LOOP 50 (to 52) | 000002  LOAD_FAST 0 (names) | 000004  GET_ITER | 000006  FOR_ITER 42 (to 50) | 000008  STORE_FAST 2 (name) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 1 (opener) | 000014  LOAD_FAST 2 (name) | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 3 (handle) | 000020  POP_BLOCK | 000022  JUMP_FORWARD 22 (to 46) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (OSError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 44 (to 44) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  BREAK_LOOP | 000040  POP_EXCEPT | 000042  JUMP_FORWARD 2 (to 46) | 000044  END_FINALLY | 000046  LOAD_FAST 3 (handle) | 000048  RETURN_VALUE | 000050  POP_BLOCK | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
def named_handler(names, opener, log):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # legacy CONTINUE_LOOP does not unwind proven blocks of its loop
    ...
    # CPython 3.7, first line 98; 78 code bytes
    # 000000  SETUP_LOOP 72 (to 74) | 000002  LOAD_FAST 0 (names) | 000004  GET_ITER | 000006  FOR_ITER 64 (to 72) | 000008  STORE_FAST 3 (name) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 1 (opener) | 000014  LOAD_FAST 3 (name) | 000016  CALL_FUNCTION 1 | 000018  STORE_FAST 4 (handle) | 000020  POP_BLOCK | 000022  JUMP_FORWARD 44 (to 68) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (OSError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 66 (to 66) | 000032  POP_TOP | 000034  STORE_FAST 5 (exc) | 000036  POP_TOP | 000038  SETUP_FINALLY 14 (to 54) | 000040  LOAD_FAST 2 (log) | 000042  LOAD_FAST 5 (exc) | 000044  CALL_FUNCTION 1 | 000046  POP_TOP | 000048  CONTINUE_LOOP 6 (to 6) | 000050  POP_BLOCK | 000052  LOAD_CONST 0 (None) | 000054  LOAD_CONST 0 (None) | 000056  STORE_FAST 5 (exc) | 000058  DELETE_FAST 5 (exc) | 000060  END_FINALLY | 000062  POP_EXCEPT | 000064  JUMP_FORWARD 2 (to 68) | 000066  END_FINALLY | 000068  LOAD_FAST 4 (handle) | 000070  RETURN_VALUE | 000072  POP_BLOCK | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def with_finally(names, opener, done):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.7, first line 107; 70 code bytes
    # 000000  SETUP_LOOP 64 (to 66) | 000002  LOAD_FAST 0 (names) | 000004  GET_ITER | 000006  FOR_ITER 56 (to 64) | 000008  STORE_FAST 3 (name) | 000010  SETUP_FINALLY 40 (to 52) | 000012  SETUP_EXCEPT 12 (to 26) | 000014  LOAD_FAST 1 (opener) | 000016  LOAD_FAST 3 (name) | 000018  CALL_FUNCTION 1 | 000020  STORE_FAST 4 (handle) | 000022  POP_BLOCK | 000024  JUMP_FORWARD 22 (to 48) | 000026  DUP_TOP | 000028  LOAD_GLOBAL 0 (OSError) | 000030  COMPARE_OP 10 (exception match) | 000032  POP_JUMP_IF_FALSE 46 (to 46) | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  CONTINUE_LOOP 6 (to 6) | 000042  POP_EXCEPT | 000044  JUMP_FORWARD 2 (to 48) | 000046  END_FINALLY | 000048  POP_BLOCK | 000050  LOAD_CONST 0 (None) | 000052  LOAD_FAST 2 (done) | 000054  CALL_FUNCTION 0 | 000056  POP_TOP | 000058  END_FINALLY | 000060  LOAD_FAST 4 (handle) | 000062  RETURN_VALUE | 000064  POP_BLOCK | 000066  LOAD_CONST 0 (None) | 000068  RETURN_VALUE | 
def with_block(items):
    for item in items:
        with item: pass
        if item:
            return item
def handler_return(items, probe):
    for item in items:
        try:
            probe(item)
        except KeyError:
            return item
    return None
