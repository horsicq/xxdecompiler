# INCOMPLETE Python module; marked fallback bodies are not recovered source
def keys(self):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # CPython 3.9, first line 4; 76 code bytes
    # 000000  LOAD_GLOBAL 0 (G) | 000002  LOAD_FAST 0 (self) | 000004  CALL_FUNCTION 1 | 000006  SETUP_WITH 48 (to 56) | 000008  POP_TOP | 000010  LOAD_FAST 0 (self) | 000012  LOAD_ATTR 1 (data) | 000014  GET_ITER | 000016  FOR_ITER 24 (to 42) | 000018  STORE_FAST 1 (wr) | 000020  LOAD_FAST 1 (wr) | 000022  CALL_FUNCTION 0 | 000024  STORE_FAST 2 (obj) | 000026  LOAD_FAST 2 (obj) | 000028  LOAD_CONST 0 (None) | 000030  IS_OP 1 | 000032  POP_JUMP_IF_FALSE 16 (to 16) | 000034  LOAD_FAST 2 (obj) | 000036  YIELD_VALUE | 000038  POP_TOP | 000040  JUMP_ABSOLUTE 16 (to 16) | 000042  POP_BLOCK | 000044  LOAD_CONST 0 (None) | 000046  DUP_TOP | 000048  DUP_TOP | 000050  CALL_FUNCTION 3 | 000052  POP_TOP | 000054  JUMP_FORWARD 16 (to 72) | 000056  WITH_EXCEPT_START | 000058  POP_JUMP_IF_TRUE 62 (to 62) | 000060  RERAISE | 000062  POP_TOP | 000064  POP_TOP | 000066  POP_TOP | 000068  POP_EXCEPT | 000070  POP_TOP | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def gen2(xs):
    for x in xs:
        try:
            g(x)
        except E:
            pass
        if x:
            (yield x)
    return None
def mdiff(line_pair_iterator, context):
    lines_to_write = 0
    while True:
        index = 0
        found_diff = False
        while found_diff is False:
            try:
                from_line, to_line, found_diff = next(line_pair_iterator)
            except StopIteration:
                return None
            index += 1
        lines_to_write = context - 1
        try:
            while lines_to_write:
                from_line, to_line, found_diff = next(line_pair_iterator)
                if found_diff:
                    lines_to_write = context - 1
                else:
                    lines_to_write -= 1
                (yield (from_line, to_line, found_diff))
        except StopIteration:
            return None
def m3(it, n):
    (yield 1)
    while True:
        f()
        try:
            while n:
                n = g(it)
        except StopIteration:
            return None
def m5(it, n):
    while True:
        f()
        try:
            while n:
                n = g(it)
                (yield n)
        except StopIteration:
            return None
def m6(it, xs):
    (yield 1)
    for x in xs:
        f()
        try:
            g(x)
        except StopIteration:
            return None
    return None
def m7(it, n):
    (yield 1)
    while n:
        f()
        try:
            n = g(n)
        except StopIteration:
            return None
    return None
def gen_finally(xs):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # CPython 3.9, first line 81; 52 code bytes
    # 000000  LOAD_FAST 0 (xs) | 000002  GET_ITER | 000004  FOR_ITER 42 (to 48) | 000006  STORE_FAST 1 (x) | 000008  SETUP_FINALLY 20 (to 30) | 000010  LOAD_GLOBAL 0 (g) | 000012  LOAD_FAST 1 (x) | 000014  CALL_FUNCTION 1 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  LOAD_GLOBAL 1 (h) | 000022  LOAD_FAST 1 (x) | 000024  CALL_FUNCTION 1 | 000026  POP_TOP | 000028  JUMP_FORWARD 10 (to 40) | 000030  LOAD_GLOBAL 1 (h) | 000032  LOAD_FAST 1 (x) | 000034  CALL_FUNCTION 1 | 000036  POP_TOP | 000038  RERAISE | 000040  LOAD_FAST 1 (x) | 000042  YIELD_VALUE | 000044  POP_TOP | 000046  JUMP_ABSOLUTE 4 (to 4) | 000048  LOAD_CONST 0 (None) | 000050  RETURN_VALUE | 
def gen_with(xs):
    # FALLBACK code object 9; creation site recovered; body unavailable
    # legacy suspension across an exception-protected region lacks a resume/exit proof
    ...
    if False:
        yield None
    # CPython 3.9, first line 89; 68 code bytes
    # 000000  LOAD_FAST 0 (xs) | 000002  GET_ITER | 000004  FOR_ITER 58 (to 64) | 000006  STORE_FAST 1 (x) | 000008  LOAD_GLOBAL 0 (G) | 000010  LOAD_FAST 1 (x) | 000012  CALL_FUNCTION 1 | 000014  SETUP_WITH 24 (to 40) | 000016  POP_TOP | 000018  LOAD_GLOBAL 1 (g) | 000020  LOAD_FAST 1 (x) | 000022  CALL_FUNCTION 1 | 000024  POP_TOP | 000026  POP_BLOCK | 000028  LOAD_CONST 0 (None) | 000030  DUP_TOP | 000032  DUP_TOP | 000034  CALL_FUNCTION 3 | 000036  POP_TOP | 000038  JUMP_FORWARD 16 (to 56) | 000040  WITH_EXCEPT_START | 000042  POP_JUMP_IF_TRUE 46 (to 46) | 000044  RERAISE | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  POP_TOP | 000056  LOAD_FAST 1 (x) | 000058  YIELD_VALUE | 000060  POP_TOP | 000062  JUMP_ABSOLUTE 4 (to 4) | 000064  LOAD_CONST 0 (None) | 000066  RETURN_VALUE | 
def gen_except_only(xs):
    try:
        (yield g(xs))
    except E:
        (yield None)
    return None
