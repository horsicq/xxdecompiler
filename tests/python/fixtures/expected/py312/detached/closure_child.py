# INCOMPLETE Python module; marked fallback bodies are not recovered source
# protected exit retains an ambiguous empty else block
...
# CPython 3.12, first line 1; 50 code bytes
# 000000  RESUME 0
# 000002  NOP
# 000004  LOAD_CONST 0 (0)
# 000006  LOAD_CONST 1 (None)
# 000008  IMPORT_NAME 0 (_missing_optional_backend)
# 000010  STORE_NAME 0 (_missing_optional_backend)
# 000012  NOP
# 000014  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000016  MAKE_FUNCTION 0
# 000018  STORE_NAME 2 (make)
# 000020  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000022  MAKE_FUNCTION 0
# 000024  STORE_NAME 3 (broken)
# 000026  RETURN_CONST 1 (None)
# 000028  PUSH_EXC_INFO
# 000030  LOAD_NAME 1 (ImportError)
# 000032  CHECK_EXC_MATCH
# 000034  POP_JUMP_IF_FALSE 3 (to 42)
# 000036  POP_TOP
# 000038  POP_EXCEPT
# 000040  JUMP_BACKWARD 14 (to 14)
# 000042  RERAISE 0
# 000044  COPY 3
# 000046  POP_EXCEPT
# 000048  RERAISE 1
# exception table: 12 encoded bytes (validated)
# exception bytes +0: 82 04 0e 00 8e 05 16 03 95 01 16 03
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def make(step):
    total = step
    def add(n):
        nonlocal total
        total += n
        return total
    return add
# FALLBACK detached definition; defaults, annotations, decorators and bases unknown
def broken(seed):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # protected exit retains an ambiguous empty else block
    ...
    # opaque compiler bindings only; cell values and creation facts remain unknown
    if False:
        count = None
    # CPython 3.12, first line 26; 64 code bytes
    # 000000  MAKE_CELL 3 (count)
    # 000002  RESUME 0
    # 000004  NOP
    # 000006  LOAD_CONST 1 (0)
    # 000008  LOAD_CONST 0 (None)
    # 000010  IMPORT_NAME 0 (_also_missing_backend)
    # 000012  STORE_FAST 1 (_also_missing_backend)
    # 000014  NOP
    # 000016  LOAD_FAST 0 (seed)
    # 000018  STORE_DEREF 3 (count)
    # 000020  LOAD_CLOSURE 3 (count)
    # 000022  BUILD_TUPLE 1
    # 000024  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000026  MAKE_FUNCTION 8 (closure)
    # 000028  STORE_FAST 2 (bump)
    # 000030  LOAD_FAST 2 (bump)
    # 000032  RETURN_VALUE
    # 000034  PUSH_EXC_INFO
    # 000036  LOAD_GLOBAL 2 (ImportError)
    # 000046  CHECK_EXC_MATCH
    # 000048  POP_JUMP_IF_FALSE 3 (to 56)
    # 000050  POP_TOP
    # 000052  POP_EXCEPT
    # 000054  JUMP_BACKWARD 20 (to 16)
    # 000056  RERAISE 0
    # 000058  COPY 3
    # 000060  POP_EXCEPT
    # 000062  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 04 11 00 91 09 1d 03 9c 01 1d 03
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def bump(n):
        nonlocal count
        count += n
        return count
