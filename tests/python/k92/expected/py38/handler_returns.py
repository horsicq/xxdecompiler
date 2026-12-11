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
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 39; 74 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 64 (to 70) | 000006  STORE_FAST 1 (s) | 000008  SETUP_FINALLY 12 (to 22) | 000010  LOAD_GLOBAL 0 (g) | 000012  LOAD_FAST 1 (s) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_ABSOLUTE 4 (to 4) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 1 (ValueError) | 000026  COMPARE_OP 10 (exception match) | 000028  POP_JUMP_IF_FALSE 66 (to 66) | 000030  POP_TOP | 000032  STORE_FAST 2 (err) | 000034  POP_TOP | 000036  SETUP_FINALLY 16 (to 54) | 000038  LOAD_FAST 2 (err) | 000040  ROT_FOUR | 000042  POP_BLOCK | 000044  POP_EXCEPT | 000046  CALL_FINALLY 6 (to 54) | 000048  ROT_TWO | 000050  POP_TOP | 000052  RETURN_VALUE | 000054  LOAD_CONST 0 (None) | 000056  STORE_FAST 2 (err) | 000058  DELETE_FAST 2 (err) | 000060  END_FINALLY | 000062  POP_EXCEPT | 000064  JUMP_ABSOLUTE 4 (to 4) | 000066  END_FINALLY | 000068  JUMP_ABSOLUTE 4 (to 4) | 000070  LOAD_CONST 0 (None) | 000072  RETURN_VALUE | 
def in_with(cm, s):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 46; 88 code bytes
    # 000000  LOAD_FAST 0 (cm) | 000002  SETUP_WITH 74 (to 78) | 000004  POP_TOP | 000006  SETUP_FINALLY 12 (to 20) | 000008  LOAD_GLOBAL 0 (g) | 000010  LOAD_FAST 1 (s) | 000012  CALL_FUNCTION 1 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  JUMP_FORWARD 54 (to 74) | 000020  DUP_TOP | 000022  LOAD_GLOBAL 1 (ValueError) | 000024  COMPARE_OP 10 (exception match) | 000026  POP_JUMP_IF_FALSE 72 (to 72) | 000028  POP_TOP | 000030  STORE_FAST 2 (err) | 000032  POP_TOP | 000034  SETUP_FINALLY 24 (to 60) | 000036  LOAD_FAST 2 (err) | 000038  ROT_FOUR | 000040  POP_BLOCK | 000042  POP_EXCEPT | 000044  CALL_FINALLY 14 (to 60) | 000046  POP_BLOCK | 000048  ROT_TWO | 000050  BEGIN_FINALLY | 000052  WITH_CLEANUP_START | 000054  WITH_CLEANUP_FINISH | 000056  POP_FINALLY 0 | 000058  RETURN_VALUE | 000060  LOAD_CONST 0 (None) | 000062  STORE_FAST 2 (err) | 000064  DELETE_FAST 2 (err) | 000066  END_FINALLY | 000068  POP_EXCEPT | 000070  JUMP_FORWARD 2 (to 74) | 000072  END_FINALLY | 000074  POP_BLOCK | 000076  BEGIN_FINALLY | 000078  WITH_CLEANUP_START | 000080  WITH_CLEANUP_FINISH | 000082  END_FINALLY | 000084  LOAD_CONST 0 (None) | 000086  RETURN_VALUE | 
def in_try(s):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 53; 88 code bytes
    # 000000  SETUP_FINALLY 62 (to 64) | 000002  SETUP_FINALLY 12 (to 16) | 000004  LOAD_GLOBAL 0 (g) | 000006  LOAD_FAST 0 (s) | 000008  CALL_FUNCTION 1 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_FORWARD 44 (to 60) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (ValueError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 58 (to 58) | 000024  POP_TOP | 000026  STORE_FAST 1 (err) | 000028  POP_TOP | 000030  SETUP_FINALLY 14 (to 46) | 000032  LOAD_FAST 1 (err) | 000034  ROT_FOUR | 000036  POP_BLOCK | 000038  POP_EXCEPT | 000040  CALL_FINALLY 4 (to 46) | 000042  POP_BLOCK | 000044  RETURN_VALUE | 000046  LOAD_CONST 0 (None) | 000048  STORE_FAST 1 (err) | 000050  DELETE_FAST 1 (err) | 000052  END_FINALLY | 000054  POP_EXCEPT | 000056  JUMP_FORWARD 2 (to 60) | 000058  END_FINALLY | 000060  POP_BLOCK | 000062  JUMP_FORWARD 20 (to 84) | 000064  DUP_TOP | 000066  LOAD_GLOBAL 2 (KeyError) | 000068  COMPARE_OP 10 (exception match) | 000070  POP_JUMP_IF_FALSE 82 (to 82) | 000072  POP_TOP | 000074  POP_TOP | 000076  POP_TOP | 000078  POP_EXCEPT | 000080  JUMP_FORWARD 2 (to 84) | 000082  END_FINALLY | 000084  LOAD_CONST 0 (None) | 000086  RETURN_VALUE | 
def in_finally_try(s):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 62; 78 code bytes
    # 000000  SETUP_FINALLY 64 (to 66) | 000002  SETUP_FINALLY 12 (to 16) | 000004  LOAD_GLOBAL 1 (g) | 000006  LOAD_FAST 0 (s) | 000008  CALL_FUNCTION 1 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_FORWARD 46 (to 62) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 2 (ValueError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 60 (to 60) | 000024  POP_TOP | 000026  STORE_FAST 1 (err) | 000028  POP_TOP | 000030  SETUP_FINALLY 16 (to 48) | 000032  LOAD_FAST 1 (err) | 000034  ROT_FOUR | 000036  POP_BLOCK | 000038  POP_EXCEPT | 000040  CALL_FINALLY 6 (to 48) | 000042  POP_BLOCK | 000044  CALL_FINALLY 20 (to 66) | 000046  RETURN_VALUE | 000048  LOAD_CONST 0 (None) | 000050  STORE_FAST 1 (err) | 000052  DELETE_FAST 1 (err) | 000054  END_FINALLY | 000056  POP_EXCEPT | 000058  JUMP_FORWARD 2 (to 62) | 000060  END_FINALLY | 000062  POP_BLOCK | 000064  BEGIN_FINALLY | 000066  LOAD_GLOBAL 0 (done) | 000068  CALL_FUNCTION 0 | 000070  POP_TOP | 000072  END_FINALLY | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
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
    # FALLBACK code object 13; creation site recovered; body unavailable
    # legacy handler header or cleanup is not proven
    ...
    # CPython 3.8, first line 92; 78 code bytes
    # 000000  SETUP_FINALLY 12 (to 14) | 000002  LOAD_GLOBAL 0 (g) | 000004  LOAD_FAST 0 (self) | 000006  CALL_FUNCTION 1 | 000008  STORE_FAST 2 (lines) | 000010  POP_BLOCK | 000012  JUMP_FORWARD 50 (to 64) | 000014  DUP_TOP | 000016  LOAD_GLOBAL 1 (OSError) | 000018  COMPARE_OP 10 (exception match) | 000020  POP_JUMP_IF_FALSE 62 (to 62) | 000022  POP_TOP | 000024  STORE_FAST 3 (err) | 000026  POP_TOP | 000028  SETUP_FINALLY 20 (to 50) | 000030  LOAD_FAST 0 (self) | 000032  LOAD_METHOD 2 (error) | 000034  LOAD_FAST 3 (err) | 000036  CALL_METHOD 1 | 000038  POP_TOP | 000040  POP_BLOCK | 000042  POP_EXCEPT | 000044  CALL_FINALLY 4 (to 50) | 000046  LOAD_CONST 0 (None) | 000048  RETURN_VALUE | 000050  LOAD_CONST 0 (None) | 000052  STORE_FAST 3 (err) | 000054  DELETE_FAST 3 (err) | 000056  END_FINALLY | 000058  POP_EXCEPT | 000060  JUMP_FORWARD 12 (to 74) | 000062  END_FINALLY | 000064  LOAD_FAST 0 (self) | 000066  LOAD_METHOD 3 (_print_lines) | 000068  LOAD_FAST 2 (lines) | 000070  CALL_METHOD 1 | 000072  POP_TOP | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
