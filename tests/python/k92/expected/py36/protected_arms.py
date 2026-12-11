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
    for x in items:
        if x:
            try:
                return f(x)
            except ValueError:
                return -1
        else:
            g()
    return None
def finally_arm(self):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.6, first line 51; 36 code bytes
    # 000000  LOAD_FAST 0 (self) | 000002  LOAD_ATTR 0 (_file) | 000004  POP_JUMP_IF_FALSE 28 (to 28) | 000006  SETUP_FINALLY 10 (to 18) | 000008  LOAD_FAST 0 (self) | 000010  LOAD_ATTR 0 (_file) | 000012  LOAD_ATTR 1 (fileno) | 000014  CALL_FUNCTION 0 | 000016  RETURN_VALUE | 000018  LOAD_GLOBAL 2 (done) | 000020  CALL_FUNCTION 0 | 000022  POP_TOP | 000024  END_FINALLY | 000026  JUMP_FORWARD 4 (to 32) | 000028  LOAD_CONST 2 (-1) | 000030  RETURN_VALUE | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
