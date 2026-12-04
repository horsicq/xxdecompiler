# INCOMPLETE Python module; marked fallback bodies are not recovered source
# opaque compiler bindings only; imports and values are not recovered source
if False:
    import _ as backend
# finally/with cleanup requires P8 pending-exit recovery
...
# CPython 3.12, first line 1; 164 code bytes
# 000000  RESUME 0
# 000002  NOP
# 000004  LOAD_CONST 0 (0)
# 000006  LOAD_CONST 1 (None)
# 000008  IMPORT_NAME 0 (optional_package)
# 000010  STORE_NAME 1 (backend)
# 000012  LOAD_NAME 4 (resource)
# 000014  BEFORE_WITH
# 000016  POP_TOP
# 000018  NOP
# 000020  PUSH_NULL
# 000022  LOAD_NAME 5 (unknown_action)
# 000024  CALL 0
# 000032  POP_TOP
# 000034  LOAD_NAME 6 (needs_release)
# 000036  POP_JUMP_IF_FALSE 8 (to 54)
# 000038  PUSH_NULL
# 000040  LOAD_NAME 7 (release_resource)
# 000042  CALL 0
# 000050  POP_TOP
# 000052  NOP
# 000054  LOAD_CONST 1 (None)
# 000056  LOAD_CONST 1 (None)
# 000058  LOAD_CONST 1 (None)
# 000060  CALL 2
# 000068  POP_TOP
# 000070  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000072  MAKE_FUNCTION 0
# 000074  STORE_NAME 8 (imported)
# 000076  RETURN_CONST 1 (None)
# 000078  PUSH_EXC_INFO
# 000080  LOAD_NAME 2 (ImportError)
# 000082  CHECK_EXC_MATCH
# 000084  POP_JUMP_IF_FALSE 5 (to 96)
# 000086  POP_TOP
# 000088  LOAD_NAME 3 (replacement)
# 000090  STORE_NAME 1 (backend)
# 000092  POP_EXCEPT
# 000094  JUMP_BACKWARD 42 (to 12)
# 000096  RERAISE 0
# 000098  COPY 3
# 000100  POP_EXCEPT
# 000102  RERAISE 1
# 000104  PUSH_EXC_INFO
# 000106  LOAD_NAME 6 (needs_release)
# 000108  POP_JUMP_IF_FALSE 8 (to 126)
# 000110  PUSH_NULL
# 000112  LOAD_NAME 7 (release_resource)
# 000114  CALL 0
# 000122  POP_TOP
# 000124  RERAISE 0
# 000126  RERAISE 0
# 000128  COPY 3
# 000130  POP_EXCEPT
# 000132  RERAISE 1
# 000134  PUSH_EXC_INFO
# 000136  WITH_EXCEPT_START
# 000138  POP_JUMP_IF_TRUE 1 (to 142)
# 000140  RERAISE 2
# 000142  POP_TOP
# 000144  POP_EXCEPT
# 000146  POP_TOP
# 000148  POP_TOP
# 000150  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000152  MAKE_FUNCTION 0
# 000154  STORE_NAME 8 (imported)
# 000156  RETURN_CONST 1 (None)
# 000158  COPY 3
# 000160  POP_EXCEPT
# 000162  RERAISE 1
# exception table: 43 encoded bytes (validated)
# exception bytes +0: 82 04 27 00 88 01 41 03 03 8a 07 34 02 91 0a 41
# exception bytes +16: 03 03 a7 07 31 03 b0 01 31 03 b4 0c 41 00 05 c1
# exception bytes +32: 00 03 41 03 03 c1 03 05 41 0f 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return backend.transform(value)
