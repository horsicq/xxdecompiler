# INCOMPLETE Python module; marked fallback bodies are not recovered source
# protected exit retains an ambiguous empty else block
...
# CPython 3.13, first line 1; 52 code bytes
# 000000  RESUME 0
# 000002  NOP
# 000004  LOAD_CONST 0 (0)
# 000006  LOAD_CONST 1 (None)
# 000008  IMPORT_NAME 0 (_missing_optional_backend)
# 000010  STORE_NAME 0 (_missing_optional_backend)
# 000012  NOP
# 000014  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000016  MAKE_FUNCTION
# 000018  STORE_NAME 2 (make)
# 000020  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000022  MAKE_FUNCTION
# 000024  STORE_NAME 3 (broken)
# 000026  RETURN_CONST 1 (None)
# 000028  PUSH_EXC_INFO
# 000030  LOAD_NAME 1 (ImportError)
# 000032  CHECK_EXC_MATCH
# 000034  POP_JUMP_IF_FALSE 3 (to 44)
# 000038  POP_TOP
# 000040  POP_EXCEPT
# 000042  JUMP_BACKWARD_NO_INTERRUPT 15 (to 14)
# 000044  RERAISE 0
# 000046  COPY 3
# 000048  POP_EXCEPT
# 000050  RERAISE 1
# exception table: 12 encoded bytes (validated)
# exception bytes +0: 82 04 0e 00 8e 06 17 03 96 01 17 03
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
    # CPython 3.13, first line 26; 68 code bytes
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
    # 000020  LOAD_FAST 3 (count)
    # 000022  BUILD_TUPLE 1
    # 000024  LOAD_CONST 2 (<marshal kind 19, count 0>)
    # 000026  MAKE_FUNCTION
    # 000028  SET_FUNCTION_ATTRIBUTE 8 (closure)
    # 000030  STORE_FAST 2 (bump)
    # 000032  LOAD_FAST 2 (bump)
    # 000034  RETURN_VALUE
    # 000036  PUSH_EXC_INFO
    # 000038  LOAD_GLOBAL 2 (ImportError)
    # 000048  CHECK_EXC_MATCH
    # 000050  POP_JUMP_IF_FALSE 3 (to 60)
    # 000054  POP_TOP
    # 000056  POP_EXCEPT
    # 000058  JUMP_BACKWARD_NO_INTERRUPT 22 (to 16)
    # 000060  RERAISE 0
    # 000062  COPY 3
    # 000064  POP_EXCEPT
    # 000066  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 04 12 00 92 0a 1f 03 9e 01 1f 03
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    def bump(n):
        nonlocal count
        count += n
        return count
