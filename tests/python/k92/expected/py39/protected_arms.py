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
    # CPython 3.9, first line 41; 64 code bytes
    # 000000  LOAD_FAST 1 (items) | 000002  GET_ITER | 000004  FOR_ITER 54 (to 60) | 000006  STORE_FAST 2 (x) | 000008  LOAD_FAST 2 (x) | 000010  POP_JUMP_IF_FALSE 52 (to 52) | 000012  SETUP_FINALLY 14 (to 28) | 000014  LOAD_GLOBAL 0 (f) | 000016  LOAD_FAST 2 (x) | 000018  CALL_FUNCTION 1 | 000020  POP_BLOCK | 000022  ROT_TWO | 000024  POP_TOP | 000026  RETURN_VALUE | 000028  DUP_TOP | 000030  LOAD_GLOBAL 1 (ValueError) | 000032  JUMP_IF_NOT_EXC_MATCH 48 (to 48) | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  POP_TOP | 000044  LOAD_CONST 1 (-1) | 000046  RETURN_VALUE | 000048  RERAISE | 000050  JUMP_ABSOLUTE 4 (to 4) | 000052  LOAD_GLOBAL 2 (g) | 000054  CALL_FUNCTION 0 | 000056  POP_TOP | 000058  JUMP_ABSOLUTE 4 (to 4) | 000060  LOAD_CONST 0 (None) | 000062  RETURN_VALUE | 
def finally_arm(self):
    if self._file:
        try:
            return self._file.fileno()
        finally:
            done()
    else:
        return -1
