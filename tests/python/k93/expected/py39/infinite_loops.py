# INCOMPLETE Python module; marked fallback bodies are not recovered source
def clear(self):
    try:
        while True:
            self.pop()
    except KeyError:
        pass
    return None
def clear2(self):
    try:
        while True:
            self.pop()
    except KeyError:
        pass
    return 5
def q0():
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 19; 50 code bytes
    # 000000  LOAD_GLOBAL 0 (a) | 000002  SETUP_WITH 24 (to 28) | 000004  POP_TOP | 000006  LOAD_GLOBAL 1 (print) | 000008  LOAD_CONST 1 (inside while with) | 000010  CALL_FUNCTION 1 | 000012  POP_TOP | 000014  POP_BLOCK | 000016  LOAD_CONST 0 (None) | 000018  DUP_TOP | 000020  DUP_TOP | 000022  CALL_FUNCTION 3 | 000024  POP_TOP | 000026  JUMP_ABSOLUTE 0 (to 0) | 000028  WITH_EXCEPT_START | 000030  POP_JUMP_IF_TRUE 34 (to 34) | 000032  RERAISE | 000034  POP_TOP | 000036  POP_TOP | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  POP_TOP | 000044  JUMP_ABSOLUTE 0 (to 0) | 000046  LOAD_CONST 0 (None) | 000048  RETURN_VALUE | 
def q1(x):
    try:
        while True:
            x = f(x)
            if x:
                break
    except KeyError:
        pass
    return x
def q2():
    while True:
        try:
            f()
        except E:
            pass
def drain(q):
    while True:
        try:
            item = q.get()
        except Empty:
            break
        handle(item)
    return None
def drain_return(q):
    while True:
        try:
            item = q.get()
        except Empty:
            return None
        handle(item)
def drain_finally(q):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.9, first line 57; 46 code bytes
    # 000000  SETUP_FINALLY 20 (to 22) | 000002  LOAD_FAST 0 (q) | 000004  LOAD_METHOD 0 (get) | 000006  CALL_METHOD 0 | 000008  STORE_FAST 1 (item) | 000010  POP_BLOCK | 000012  LOAD_FAST 0 (q) | 000014  LOAD_METHOD 1 (done) | 000016  CALL_METHOD 0 | 000018  POP_TOP | 000020  JUMP_FORWARD 10 (to 32) | 000022  LOAD_FAST 0 (q) | 000024  LOAD_METHOD 1 (done) | 000026  CALL_METHOD 0 | 000028  POP_TOP | 000030  RERAISE | 000032  LOAD_GLOBAL 2 (handle) | 000034  LOAD_FAST 1 (item) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 0 (to 0) | 000042  LOAD_CONST 0 (None) | 000044  RETURN_VALUE | 
