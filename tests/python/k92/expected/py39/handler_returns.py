# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(s):
    try:
        a = g(s)
    except ValueError as err:
        return str(err)
    return a
def f2(s):
    try:
        a = g(s)
    except ValueError as err:
        show(err)
        return None
    return a
def two_returns(s, flag):
    try:
        a = g(s)
    except ValueError as err:
        if flag:
            return str(err)
        log(err)
        return None
    return a
def typed_then_named(s):
    try:
        a = g(s)
    except KeyError:
        return 1
    except ValueError as err:
        return err.args
    return a
def in_loop(items):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # effectful continuation after restoring exception state is not factored
    ...
    # CPython 3.9, first line 39; 72 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 62 (to 68) | 000006  STORE_FAST 1 (s) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_GLOBAL 0 (g) | 000012  LOAD_FAST 1 (s) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_ABSOLUTE 4 (to 4) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 1 (ValueError) | 000026  JUMP_IF_NOT_EXC_MATCH 64 (to 64) | 000028  POP_TOP | 000030  STORE_FAST 2 (err) | 000032  POP_TOP | 000034  SETUP_FINALLY 20 (to 56) | 000036  LOAD_FAST 2 (err) | 000038  POP_BLOCK | 000040  ROT_FOUR | 000042  POP_EXCEPT | 000044  LOAD_CONST 0 (None) | 000046  STORE_FAST 2 (err) | 000048  DELETE_FAST 2 (err) | 000050  ROT_TWO | 000052  POP_TOP | 000054  RETURN_VALUE | 000056  LOAD_CONST 0 (None) | 000058  STORE_FAST 2 (err) | 000060  DELETE_FAST 2 (err) | 000062  RERAISE | 000064  RERAISE | 000066  JUMP_ABSOLUTE 4 (to 4) | 000068  LOAD_CONST 0 (None) | 000070  RETURN_VALUE | 
def in_with(cm, s):
    with cm:
        try:
            g(s)
        except ValueError as err:
            return err
    return None
def in_try(s):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.9, first line 53; 84 code bytes
    # 000000  SETUP_FINALLY 60 (to 62) | 000002  SETUP_FINALLY 12 (to 16) | 000004  LOAD_GLOBAL 0 (g) | 000006  LOAD_FAST 0 (s) | 000008  CALL_FUNCTION 1 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_FORWARD 42 (to 58) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (ValueError) | 000020  JUMP_IF_NOT_EXC_MATCH 56 (to 56) | 000022  POP_TOP | 000024  STORE_FAST 1 (err) | 000026  POP_TOP | 000028  SETUP_FINALLY 18 (to 48) | 000030  LOAD_FAST 1 (err) | 000032  POP_BLOCK | 000034  ROT_FOUR | 000036  POP_EXCEPT | 000038  LOAD_CONST 0 (None) | 000040  STORE_FAST 1 (err) | 000042  DELETE_FAST 1 (err) | 000044  POP_BLOCK | 000046  RETURN_VALUE | 000048  LOAD_CONST 0 (None) | 000050  STORE_FAST 1 (err) | 000052  DELETE_FAST 1 (err) | 000054  RERAISE | 000056  RERAISE | 000058  POP_BLOCK | 000060  JUMP_FORWARD 18 (to 80) | 000062  DUP_TOP | 000064  LOAD_GLOBAL 2 (KeyError) | 000066  JUMP_IF_NOT_EXC_MATCH 78 (to 78) | 000068  POP_TOP | 000070  POP_TOP | 000072  POP_TOP | 000074  POP_EXCEPT | 000076  JUMP_FORWARD 2 (to 80) | 000078  RERAISE | 000080  LOAD_CONST 0 (None) | 000082  RETURN_VALUE | 
def in_finally_try(s):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.9, first line 62; 86 code bytes
    # 000000  SETUP_FINALLY 72 (to 74) | 000002  SETUP_FINALLY 12 (to 16) | 000004  LOAD_GLOBAL 0 (g) | 000006  LOAD_FAST 0 (s) | 000008  CALL_FUNCTION 1 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_FORWARD 48 (to 64) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (ValueError) | 000020  JUMP_IF_NOT_EXC_MATCH 62 (to 62) | 000022  POP_TOP | 000024  STORE_FAST 1 (err) | 000026  POP_TOP | 000028  SETUP_FINALLY 24 (to 54) | 000030  LOAD_FAST 1 (err) | 000032  POP_BLOCK | 000034  ROT_FOUR | 000036  POP_EXCEPT | 000038  LOAD_CONST 0 (None) | 000040  STORE_FAST 1 (err) | 000042  DELETE_FAST 1 (err) | 000044  POP_BLOCK | 000046  LOAD_GLOBAL 2 (done) | 000048  CALL_FUNCTION 0 | 000050  POP_TOP | 000052  RETURN_VALUE | 000054  LOAD_CONST 0 (None) | 000056  STORE_FAST 1 (err) | 000058  DELETE_FAST 1 (err) | 000060  RERAISE | 000062  RERAISE | 000064  POP_BLOCK | 000066  LOAD_GLOBAL 2 (done) | 000068  CALL_FUNCTION 0 | 000070  POP_TOP | 000072  JUMP_FORWARD 8 (to 82) | 000074  LOAD_GLOBAL 2 (done) | 000076  CALL_FUNCTION 0 | 000078  POP_TOP | 000080  RERAISE | 000082  LOAD_CONST 0 (None) | 000084  RETURN_VALUE | 
def global_name(s):
    global gerr
    global gerr
    try:
        g(s)
    except ValueError as gerr:
        return gerr
    return None
def closure_name(s):
    try:
        g(s)
    except ValueError as err:
        return lambda : err
    return None
def do_longlist(self, arg):
    try:
        lines = g(self)
    except OSError as err:
        self.error(err)
        return None
    else:
        self._print_lines(lines)
    return None
def with_else(self, arg):
    try:
        lines = g(self)
    except OSError as err:
        self.error(err)
        return None
    else:
        self._print_lines(lines)
    return None
