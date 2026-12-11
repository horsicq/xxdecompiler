# INCOMPLETE Python module; marked fallback bodies are not recovered source
def fb_a(self):
    try:
        g()
    finally:
        if self.x:
            h()
        elif self.y:
            k()
def fb_b(self):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 14; 30 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_GLOBAL 2 (g) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  CALL_FINALLY 2 (to 12) | 000010  RETURN_VALUE | 000012  LOAD_FAST 0 (self) | 000014  LOAD_ATTR 0 (x) | 000016  POP_JUMP_IF_FALSE 24 (to 24) | 000018  LOAD_GLOBAL 1 (h) | 000020  CALL_FUNCTION 0 | 000022  POP_TOP | 000024  END_FINALLY | 000026  LOAD_CONST 0 (None) | 000028  RETURN_VALUE | 
def fb_c(self):
    for i in self:
        try:
            g()
        finally:
            if i:
                h()
def fb_d(self):
    try:
        g()
    finally:
        if self.x:
            h()
    print(2)
def fb_e(self):
    try:
        g()
    except KeyError:
        pass
    finally:
        if self.x:
            h()
def fb_f(self):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 46; 36 code bytes
    # 000000  LOAD_CONST 0 (None) | 000002  SETUP_FINALLY 10 (to 14) | 000004  LOAD_GLOBAL 1 (g) | 000006  CALL_FUNCTION 0 | 000008  POP_TOP | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  LOAD_FAST 0 (self) | 000016  LOAD_ATTR 0 (x) | 000018  POP_JUMP_IF_FALSE 28 (to 28) | 000020  POP_FINALLY 0 | 000022  POP_TOP | 000024  LOAD_CONST 1 (1) | 000026  RETURN_VALUE | 000028  END_FINALLY | 000030  POP_TOP | 000032  LOAD_CONST 0 (None) | 000034  RETURN_VALUE | 
def fb_g2(self):
    try:
        g()
    finally:
        while self.x:
            h()
