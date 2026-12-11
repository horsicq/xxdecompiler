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
    # CPython 3.7, first line 14; 26 code bytes
    # 000000  SETUP_FINALLY 6 (to 8) | 000002  LOAD_GLOBAL 0 (g) | 000004  CALL_FUNCTION 0 | 000006  RETURN_VALUE | 000008  LOAD_FAST 0 (self) | 000010  LOAD_ATTR 1 (x) | 000012  POP_JUMP_IF_FALSE 20 (to 20) | 000014  LOAD_GLOBAL 2 (h) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  END_FINALLY | 000022  LOAD_CONST 0 (None) | 000024  RETURN_VALUE | 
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
    # CPython 3.7, first line 46; 28 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_GLOBAL 0 (g) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  LOAD_CONST 0 (None) | 000012  LOAD_FAST 0 (self) | 000014  LOAD_ATTR 1 (x) | 000016  POP_JUMP_IF_FALSE 22 (to 22) | 000018  LOAD_CONST 1 (1) | 000020  RETURN_VALUE | 000022  END_FINALLY | 000024  LOAD_CONST 0 (None) | 000026  RETURN_VALUE | 
def fb_g2(self):
    try:
        g()
    finally:
        while self.x:
            h()
