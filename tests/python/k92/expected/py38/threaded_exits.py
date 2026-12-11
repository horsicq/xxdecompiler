# INCOMPLETE Python module; marked fallback bodies are not recovered source
def close(self):
    try:
        super().close()
    finally:
        if self.fp:
            self._close_conn()
def close2(self):
    try:
        g()
    finally:
        h()
def close3(self):
    try:
        g()
    finally:
        if self.fp:
            h()
        k()
def do_add(self, line):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.8, first line 26; 80 code bytes
    # 000000  LOAD_FAST 0 (self) | 000002  LOAD_ATTR 0 (stats) | 000004  POP_JUMP_IF_FALSE 68 (to 68) | 000006  SETUP_FINALLY 16 (to 24) | 000008  LOAD_FAST 0 (self) | 000010  LOAD_ATTR 0 (stats) | 000012  LOAD_METHOD 1 (add) | 000014  LOAD_FAST 1 (line) | 000016  CALL_METHOD 1 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_ABSOLUTE 76 (to 76) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 2 (OSError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 64 (to 64) | 000032  POP_TOP | 000034  STORE_FAST 2 (e) | 000036  POP_TOP | 000038  SETUP_FINALLY 12 (to 52) | 000040  LOAD_GLOBAL 3 (print) | 000042  LOAD_FAST 2 (e) | 000044  CALL_FUNCTION 1 | 000046  POP_TOP | 000048  POP_BLOCK | 000050  BEGIN_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  STORE_FAST 2 (e) | 000056  DELETE_FAST 2 (e) | 000058  END_FINALLY | 000060  POP_EXCEPT | 000062  JUMP_ABSOLUTE 76 (to 76) | 000064  END_FINALLY | 000066  JUMP_FORWARD 8 (to 76) | 000068  LOAD_GLOBAL 3 (print) | 000070  LOAD_CONST 1 (2) | 000072  CALL_FUNCTION 1 | 000074  POP_TOP | 000076  LOAD_CONST 2 (0) | 000078  RETURN_VALUE | 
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
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.8, first line 46; 88 code bytes
    # 000000  LOAD_FAST 1 (x) | 000002  POP_JUMP_IF_FALSE 78 (to 78) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_GLOBAL 0 (g) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_ABSOLUTE 84 (to 84) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (OSError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 56 (to 56) | 000024  POP_TOP | 000026  STORE_FAST 2 (e) | 000028  POP_TOP | 000030  SETUP_FINALLY 12 (to 44) | 000032  LOAD_GLOBAL 2 (print) | 000034  LOAD_FAST 2 (e) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  POP_BLOCK | 000042  BEGIN_FINALLY | 000044  LOAD_CONST 0 (None) | 000046  STORE_FAST 2 (e) | 000048  DELETE_FAST 2 (e) | 000050  END_FINALLY | 000052  POP_EXCEPT | 000054  JUMP_ABSOLUTE 84 (to 84) | 000056  DUP_TOP | 000058  LOAD_GLOBAL 3 (KeyError) | 000060  COMPARE_OP 10 (exception match) | 000062  POP_JUMP_IF_FALSE 74 (to 74) | 000064  POP_TOP | 000066  POP_TOP | 000068  POP_TOP | 000070  POP_EXCEPT | 000072  JUMP_ABSOLUTE 84 (to 84) | 000074  END_FINALLY | 000076  JUMP_FORWARD 6 (to 84) | 000078  LOAD_GLOBAL 4 (h) | 000080  CALL_FUNCTION 0 | 000082  POP_TOP | 000084  LOAD_CONST 1 (0) | 000086  RETURN_VALUE | 
def t_b(self, x):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy handler header or cleanup is not proven
    ...
    # CPython 3.8, first line 58; 70 code bytes
    # 000000  LOAD_FAST 1 (x) | 000002  POP_JUMP_IF_FALSE 60 (to 60) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_GLOBAL 0 (g) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_ABSOLUTE 66 (to 66) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (OSError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 56 (to 56) | 000024  POP_TOP | 000026  STORE_FAST 2 (e) | 000028  POP_TOP | 000030  SETUP_FINALLY 12 (to 44) | 000032  LOAD_FAST 2 (e) | 000034  ROT_FOUR | 000036  POP_BLOCK | 000038  POP_EXCEPT | 000040  CALL_FINALLY 2 (to 44) | 000042  RETURN_VALUE | 000044  LOAD_CONST 0 (None) | 000046  STORE_FAST 2 (e) | 000048  DELETE_FAST 2 (e) | 000050  END_FINALLY | 000052  POP_EXCEPT | 000054  JUMP_ABSOLUTE 66 (to 66) | 000056  END_FINALLY | 000058  JUMP_FORWARD 6 (to 66) | 000060  LOAD_GLOBAL 2 (h) | 000062  CALL_FUNCTION 0 | 000064  POP_TOP | 000066  LOAD_CONST 1 (0) | 000068  RETURN_VALUE | 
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
    # CPython 3.8, first line 80; 80 code bytes
    # 000000  LOAD_FAST 1 (x) | 000002  GET_ITER | 000004  FOR_ITER 70 (to 76) | 000006  STORE_FAST 2 (i) | 000008  LOAD_FAST 2 (i) | 000010  POP_JUMP_IF_FALSE 68 (to 68) | 000012  SETUP_FINALLY 10 (to 24) | 000014  LOAD_GLOBAL 0 (g) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_ABSOLUTE 74 (to 74) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 1 (OSError) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 64 (to 64) | 000032  POP_TOP | 000034  STORE_FAST 3 (e) | 000036  POP_TOP | 000038  SETUP_FINALLY 12 (to 52) | 000040  LOAD_GLOBAL 2 (print) | 000042  LOAD_FAST 3 (e) | 000044  CALL_FUNCTION 1 | 000046  POP_TOP | 000048  POP_BLOCK | 000050  BEGIN_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  STORE_FAST 3 (e) | 000056  DELETE_FAST 3 (e) | 000058  END_FINALLY | 000060  POP_EXCEPT | 000062  JUMP_ABSOLUTE 74 (to 74) | 000064  END_FINALLY | 000066  JUMP_ABSOLUTE 4 (to 4) | 000068  LOAD_GLOBAL 3 (h) | 000070  CALL_FUNCTION 0 | 000072  POP_TOP | 000074  JUMP_ABSOLUTE 4 (to 4) | 000076  LOAD_CONST 0 (None) | 000078  RETURN_VALUE | 
def t_e(self, x):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.8, first line 90; 78 code bytes
    # 000000  LOAD_FAST 1 (x) | 000002  POP_JUMP_IF_FALSE 60 (to 60) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_GLOBAL 0 (g) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_ABSOLUTE 74 (to 74) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 1 (OSError) | 000020  COMPARE_OP 10 (exception match) | 000022  POP_JUMP_IF_FALSE 56 (to 56) | 000024  POP_TOP | 000026  STORE_FAST 2 (e) | 000028  POP_TOP | 000030  SETUP_FINALLY 12 (to 44) | 000032  LOAD_GLOBAL 2 (print) | 000034  LOAD_FAST 2 (e) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  POP_BLOCK | 000042  BEGIN_FINALLY | 000044  LOAD_CONST 0 (None) | 000046  STORE_FAST 2 (e) | 000048  DELETE_FAST 2 (e) | 000050  END_FINALLY | 000052  POP_EXCEPT | 000054  JUMP_ABSOLUTE 74 (to 74) | 000056  END_FINALLY | 000058  JUMP_FORWARD 14 (to 74) | 000060  LOAD_FAST 1 (x) | 000062  LOAD_CONST 1 (1) | 000064  COMPARE_OP 4 (>) | 000066  POP_JUMP_IF_FALSE 74 (to 74) | 000068  LOAD_GLOBAL 3 (h) | 000070  CALL_FUNCTION 0 | 000072  POP_TOP | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
