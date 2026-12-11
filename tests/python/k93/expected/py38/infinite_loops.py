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
    while True:
        with a:
            print('inside while with')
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
    # CPython 3.8, first line 57; 38 code bytes
    # 000000  SETUP_FINALLY 12 (to 14) | 000002  LOAD_FAST 0 (q) | 000004  LOAD_METHOD 1 (get) | 000006  CALL_METHOD 0 | 000008  STORE_FAST 1 (item) | 000010  POP_BLOCK | 000012  BEGIN_FINALLY | 000014  LOAD_FAST 0 (q) | 000016  LOAD_METHOD 0 (done) | 000018  CALL_METHOD 0 | 000020  POP_TOP | 000022  END_FINALLY | 000024  LOAD_GLOBAL 2 (handle) | 000026  LOAD_FAST 1 (item) | 000028  CALL_FUNCTION 1 | 000030  POP_TOP | 000032  JUMP_ABSOLUTE 0 (to 0) | 000034  LOAD_CONST 0 (None) | 000036  RETURN_VALUE | 
