# INCOMPLETE Python module; marked fallback bodies are not recovered source
def fb_a(self):
    try:
        g()
    finally:
        if self.x:
            h()
        elif self.y:
            k()
    return None
def fb_b(self):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 14; 42 code bytes
    # 000000  SETUP_FINALLY 22 (to 24) | 000002  LOAD_GLOBAL 0 (g) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  LOAD_FAST 0 (self) | 000010  LOAD_ATTR 1 (x) | 000012  POP_JUMP_IF_FALSE 20 (to 20) | 000014  LOAD_GLOBAL 2 (h) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  RETURN_VALUE | 000022  JUMP_FORWARD 14 (to 38) | 000024  LOAD_FAST 0 (self) | 000026  LOAD_ATTR 1 (x) | 000028  POP_JUMP_IF_FALSE 36 (to 36) | 000030  LOAD_GLOBAL 2 (h) | 000032  CALL_FUNCTION 0 | 000034  POP_TOP | 000036  RERAISE | 000038  LOAD_CONST 0 (None) | 000040  RETURN_VALUE | 
def fb_c(self):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 21; 48 code bytes
    # 000000  LOAD_FAST 0 (self) | 000002  GET_ITER | 000004  FOR_ITER 38 (to 44) | 000006  STORE_FAST 1 (i) | 000008  SETUP_FINALLY 20 (to 30) | 000010  LOAD_GLOBAL 0 (g) | 000012  CALL_FUNCTION 0 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  LOAD_FAST 1 (i) | 000020  POP_JUMP_IF_FALSE 42 (to 42) | 000022  LOAD_GLOBAL 1 (h) | 000024  CALL_FUNCTION 0 | 000026  POP_TOP | 000028  JUMP_ABSOLUTE 4 (to 4) | 000030  LOAD_FAST 1 (i) | 000032  POP_JUMP_IF_FALSE 40 (to 40) | 000034  LOAD_GLOBAL 1 (h) | 000036  CALL_FUNCTION 0 | 000038  POP_TOP | 000040  RERAISE | 000042  JUMP_ABSOLUTE 4 (to 4) | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
def fb_d(self):
    try:
        g()
    finally:
        if self.x:
            h()
    print(2)
def fb_e(self):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 37; 66 code bytes
    # 000000  SETUP_FINALLY 46 (to 48) | 000002  SETUP_FINALLY 10 (to 14) | 000004  LOAD_GLOBAL 0 (g) | 000006  CALL_FUNCTION 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  JUMP_FORWARD 18 (to 32) | 000014  DUP_TOP | 000016  LOAD_GLOBAL 1 (KeyError) | 000018  JUMP_IF_NOT_EXC_MATCH 30 (to 30) | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_TOP | 000026  POP_EXCEPT | 000028  JUMP_FORWARD 2 (to 32) | 000030  RERAISE | 000032  POP_BLOCK | 000034  LOAD_FAST 0 (self) | 000036  LOAD_ATTR 2 (x) | 000038  POP_JUMP_IF_FALSE 62 (to 62) | 000040  LOAD_GLOBAL 3 (h) | 000042  CALL_FUNCTION 0 | 000044  POP_TOP | 000046  JUMP_FORWARD 14 (to 62) | 000048  LOAD_FAST 0 (self) | 000050  LOAD_ATTR 2 (x) | 000052  POP_JUMP_IF_FALSE 60 (to 60) | 000054  LOAD_GLOBAL 3 (h) | 000056  CALL_FUNCTION 0 | 000058  POP_TOP | 000060  RERAISE | 000062  LOAD_CONST 0 (None) | 000064  RETURN_VALUE | 
def fb_f(self):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 46; 46 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_GLOBAL 0 (g) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  LOAD_FAST 0 (self) | 000012  LOAD_ATTR 1 (x) | 000014  POP_JUMP_IF_FALSE 42 (to 42) | 000016  LOAD_CONST 1 (1) | 000018  RETURN_VALUE | 000020  JUMP_FORWARD 20 (to 42) | 000022  LOAD_FAST 0 (self) | 000024  LOAD_ATTR 1 (x) | 000026  POP_JUMP_IF_FALSE 40 (to 40) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  LOAD_CONST 1 (1) | 000038  RETURN_VALUE | 000040  RERAISE | 000042  LOAD_CONST 0 (None) | 000044  RETURN_VALUE | 
def fb_g2(self):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 53; 46 code bytes
    # 000000  SETUP_FINALLY 24 (to 26) | 000002  LOAD_GLOBAL 0 (g) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  LOAD_FAST 0 (self) | 000012  LOAD_ATTR 1 (x) | 000014  POP_JUMP_IF_FALSE 42 (to 42) | 000016  LOAD_GLOBAL 2 (h) | 000018  CALL_FUNCTION 0 | 000020  POP_TOP | 000022  JUMP_ABSOLUTE 10 (to 10) | 000024  JUMP_FORWARD 16 (to 42) | 000026  LOAD_FAST 0 (self) | 000028  LOAD_ATTR 1 (x) | 000030  POP_JUMP_IF_FALSE 40 (to 40) | 000032  LOAD_GLOBAL 2 (h) | 000034  CALL_FUNCTION 0 | 000036  POP_TOP | 000038  JUMP_ABSOLUTE 26 (to 26) | 000040  RERAISE | 000042  LOAD_CONST 0 (None) | 000044  RETURN_VALUE | 
