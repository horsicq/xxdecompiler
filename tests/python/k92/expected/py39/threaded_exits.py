# INCOMPLETE Python module; marked fallback bodies are not recovered source
def close(self):
    try:
        super().close()
    finally:
        if self.fp:
            self._close_conn()
    return None
def close2(self):
    try:
        g()
    finally:
        h()
    return None
def close3(self):
    try:
        g()
    finally:
        if self.fp:
            h()
        k()
    return None
def do_add(self, line):
    if self.stats:
        try:
            self.stats.add(line)
        except OSError as e:
            print(e)
    else:
        print(2)
    return 0
def do_add2(self, line):
    if self.stats:
        try:
            self.stats.add(line)
        except OSError:
            print(1)
    else:
        print(2)
    return 0
def t_a(self, x):
    if x:
        try:
            g()
        except OSError as e:
            print(e)
        except KeyError:
            pass
    else:
        h()
    return 0
def t_b(self, x):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.9, first line 58; 68 code bytes
    # 000000  LOAD_FAST 1 (x) | 000002  POP_JUMP_IF_FALSE 58 (to 58) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_GLOBAL 0 (g) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_ABSOLUTE 64 (to 64) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (OSError) | 000020  JUMP_IF_NOT_EXC_MATCH 54 (to 54) | 000022  POP_TOP | 000024  STORE_FAST 2 (e) | 000026  POP_TOP | 000028  SETUP_FINALLY 16 (to 46) | 000030  LOAD_FAST 2 (e) | 000032  POP_BLOCK | 000034  ROT_FOUR | 000036  POP_EXCEPT | 000038  LOAD_CONST 0 (None) | 000040  STORE_FAST 2 (e) | 000042  DELETE_FAST 2 (e) | 000044  RETURN_VALUE | 000046  LOAD_CONST 0 (None) | 000048  STORE_FAST 2 (e) | 000050  DELETE_FAST 2 (e) | 000052  RERAISE | 000054  RERAISE | 000056  JUMP_FORWARD 6 (to 64) | 000058  LOAD_GLOBAL 2 (h) | 000060  CALL_FUNCTION 0 | 000062  POP_TOP | 000064  LOAD_CONST 1 (0) | 000066  RETURN_VALUE | 
def t_c(self, x):
    if x:
        try:
            g()
        except OSError as e:
            print(e)
        else:
            k()
    else:
        h()
    return 0
def t_d(self, x):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.9, first line 80; 82 code bytes
    # 000000  LOAD_FAST 1 (x) | 000002  GET_ITER | 000004  FOR_ITER 72 (to 78) | 000006  STORE_FAST 2 (i) | 000008  LOAD_FAST 2 (i) | 000010  POP_JUMP_IF_FALSE 70 (to 70) | 000012  SETUP_FINALLY 10 (to 24) | 000014  LOAD_GLOBAL 0 (g) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_ABSOLUTE 76 (to 76) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 1 (OSError) | 000028  JUMP_IF_NOT_EXC_MATCH 66 (to 66) | 000030  POP_TOP | 000032  STORE_FAST 3 (e) | 000034  POP_TOP | 000036  SETUP_FINALLY 20 (to 58) | 000038  LOAD_GLOBAL 2 (print) | 000040  LOAD_FAST 3 (e) | 000042  CALL_FUNCTION 1 | 000044  POP_TOP | 000046  POP_BLOCK | 000048  POP_EXCEPT | 000050  LOAD_CONST 0 (None) | 000052  STORE_FAST 3 (e) | 000054  DELETE_FAST 3 (e) | 000056  JUMP_ABSOLUTE 76 (to 76) | 000058  LOAD_CONST 0 (None) | 000060  STORE_FAST 3 (e) | 000062  DELETE_FAST 3 (e) | 000064  RERAISE | 000066  RERAISE | 000068  JUMP_ABSOLUTE 4 (to 4) | 000070  LOAD_GLOBAL 3 (h) | 000072  CALL_FUNCTION 0 | 000074  POP_TOP | 000076  JUMP_ABSOLUTE 4 (to 4) | 000078  LOAD_CONST 0 (None) | 000080  RETURN_VALUE | 
def t_e(self, x):
    if x:
        try:
            g()
        except OSError as e:
            print(e)
    elif x > 1:
        h()
    return None
