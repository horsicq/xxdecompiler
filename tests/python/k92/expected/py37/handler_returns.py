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
    for s in items:
        try:
            g(s)
        except ValueError as err:
            return err
    return None
def in_with(cm, s):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # return retains an unproven stack or handler state
    ...
    # CPython 3.7, first line 46; 68 code bytes
    # 000000  LOAD_FAST 0 (cm) | 000002  SETUP_WITH 54 (to 58) | 000004  POP_TOP | 000006  SETUP_EXCEPT 12 (to 20) | 000008  LOAD_GLOBAL 0 (g) | 000010  LOAD_FAST 1 (s) | 000012  CALL_FUNCTION 1 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  JUMP_FORWARD 34 (to 54) | 000020  DUP_TOP | 000022  LOAD_GLOBAL 1 (ValueError) | 000024  COMPARE_OP 10 (exception match) | 000026  POP_JUMP_IF_FALSE 52 (to 52) | 000028  POP_TOP | 000030  STORE_FAST 2 (err) | 000032  POP_TOP | 000034  SETUP_FINALLY 4 (to 40) | 000036  LOAD_FAST 2 (err) | 000038  RETURN_VALUE | 000040  LOAD_CONST 0 (None) | 000042  STORE_FAST 2 (err) | 000044  DELETE_FAST 2 (err) | 000046  END_FINALLY | 000048  POP_EXCEPT | 000050  JUMP_FORWARD 2 (to 54) | 000052  END_FINALLY | 000054  POP_BLOCK | 000056  LOAD_CONST 0 (None) | 000058  WITH_CLEANUP_START | 000060  WITH_CLEANUP_FINISH | 000062  END_FINALLY | 000064  LOAD_CONST 0 (None) | 000066  RETURN_VALUE | 
def in_try(s):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy handler header or cleanup is not proven
    ...
    # CPython 3.7, first line 53; 78 code bytes
    # 000000  SETUP_EXCEPT 52 (to 54) | 000002  SETUP_EXCEPT 12 (to 16) | 000004  LOAD_GLOBAL 0 (g) | 000006  LOAD_FAST 0 (s) | 000008  CALL_FUNCTION 1 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_FORWARD 34 (to 50) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (ValueError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 48 (to 48) | 000024  POP_TOP | 000026  STORE_FAST 1 (err) | 000028  POP_TOP | 000030  SETUP_FINALLY 4 (to 36) | 000032  LOAD_FAST 1 (err) | 000034  RETURN_VALUE | 000036  LOAD_CONST 0 (None) | 000038  STORE_FAST 1 (err) | 000040  DELETE_FAST 1 (err) | 000042  END_FINALLY | 000044  POP_EXCEPT | 000046  JUMP_FORWARD 2 (to 50) | 000048  END_FINALLY | 000050  POP_BLOCK | 000052  JUMP_FORWARD 20 (to 74) | 000054  DUP_TOP | 000056  LOAD_GLOBAL 2 (KeyError) | 000058  COMPARE_OP 10 (exception match) | 000060  POP_JUMP_IF_FALSE 72 (to 72) | 000062  POP_TOP | 000064  POP_TOP | 000066  POP_TOP | 000068  POP_EXCEPT | 000070  JUMP_FORWARD 2 (to 74) | 000072  END_FINALLY | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def in_finally_try(s):
    try:
        g(s)
    except ValueError as err:
        return err
    finally:
        done()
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
