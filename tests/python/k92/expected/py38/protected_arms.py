# INCOMPLETE Python module; marked fallback bodies are not recovered source
def fileno(self):
    if self._file:
        try:
            return self._file.fileno()
        except ValueError:
            return -1
    else:
        return -1
def raises(self):
    if self._file:
        try:
            return self._file.fileno()
        except ValueError as e:
            raise OSError(e)
    return -2
def elif_arm(self, x):
    if x:
        try:
            return f()
        except KeyError:
            return 1
    elif x is None:
        return 2
    return 3
def handler_completes(self):
    if self._file:
        try:
            return self._file.fileno()
        except ValueError:
            pass
    else:
        return -1
    return None
def in_loop(self, items):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.8, first line 41; 66 code bytes
    # 000000  LOAD_FAST 1 (items) | 000002  GET_ITER | 000004  FOR_ITER 56 (to 62) | 000006  STORE_FAST 2 (x) | 000008  LOAD_FAST 2 (x) | 000010  POP_JUMP_IF_FALSE 54 (to 54) | 000012  SETUP_FINALLY 14 (to 28) | 000014  LOAD_GLOBAL 0 (f) | 000016  LOAD_FAST 2 (x) | 000018  CALL_FUNCTION 1 | 000020  POP_BLOCK | 000022  ROT_TWO | 000024  POP_TOP | 000026  RETURN_VALUE | 000028  DUP_TOP | 000030  LOAD_GLOBAL 1 (ValueError) | 000032  COMPARE_OP 10 (exception match) | 000034  POP_JUMP_IF_FALSE 50 (to 50) | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_EXCEPT | 000044  POP_TOP | 000046  LOAD_CONST 1 (-1) | 000048  RETURN_VALUE | 000050  END_FINALLY | 000052  JUMP_ABSOLUTE 4 (to 4) | 000054  LOAD_GLOBAL 2 (g) | 000056  CALL_FUNCTION 0 | 000058  POP_TOP | 000060  JUMP_ABSOLUTE 4 (to 4) | 000062  LOAD_CONST 0 (None) | 000064  RETURN_VALUE | 
def finally_arm(self):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.8, first line 51; 40 code bytes
    # 000000  LOAD_FAST 0 (self) | 000002  LOAD_ATTR 0 (_file) | 000004  POP_JUMP_IF_FALSE 32 (to 32) | 000006  SETUP_FINALLY 14 (to 22) | 000008  LOAD_FAST 0 (self) | 000010  LOAD_ATTR 0 (_file) | 000012  LOAD_METHOD 2 (fileno) | 000014  CALL_METHOD 0 | 000016  POP_BLOCK | 000018  CALL_FINALLY 2 (to 22) | 000020  RETURN_VALUE | 000022  LOAD_GLOBAL 1 (done) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  END_FINALLY | 000030  JUMP_FORWARD 4 (to 36) | 000032  LOAD_CONST 1 (-1) | 000034  RETURN_VALUE | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 
