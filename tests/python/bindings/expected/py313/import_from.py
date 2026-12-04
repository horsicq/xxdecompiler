# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source traversal would change name/local/constant table order
...
# CPython 3.13, first line 1; 168 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 0 (0)
# 000004  LOAD_CONST 1 (<marshal kind 14, count 1>)
# 000006  IMPORT_NAME 0 (invented_package)
# 000008  IMPORT_FROM 1 (implementation)
# 000010  STORE_NAME 2 (backend)
# 000012  POP_TOP
# 000014  LOAD_NAME 3 (guard)
# 000016  BEFORE_WITH
# 000018  POP_TOP
# 000020  NOP
# 000022  LOAD_NAME 4 (action)
# 000024  PUSH_NULL
# 000026  CALL 0
# 000034  POP_TOP
# 000036  LOAD_NAME 3 (guard)
# 000038  TO_BOOL
# 000046  POP_JUMP_IF_FALSE 7 (to 64)
# 000050  LOAD_NAME 5 (cleanup)
# 000052  PUSH_NULL
# 000054  CALL 0
# 000062  POP_TOP
# 000064  LOAD_CONST 2 (None)
# 000066  LOAD_CONST 2 (None)
# 000068  LOAD_CONST 2 (None)
# 000070  CALL 2
# 000078  POP_TOP
# 000080  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000082  MAKE_FUNCTION
# 000084  STORE_NAME 6 (imported)
# 000086  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000088  MAKE_FUNCTION
# 000090  STORE_NAME 7 (safe)
# 000092  RETURN_CONST 2 (None)
# 000094  PUSH_EXC_INFO
# 000096  LOAD_NAME 3 (guard)
# 000098  TO_BOOL
# 000106  POP_JUMP_IF_FALSE 8 (to 126)
# 000110  LOAD_NAME 5 (cleanup)
# 000112  PUSH_NULL
# 000114  CALL 0
# 000122  POP_TOP
# 000124  RERAISE 0
# 000126  RERAISE 0
# 000128  COPY 3
# 000130  POP_EXCEPT
# 000132  RERAISE 1
# 000134  PUSH_EXC_INFO
# 000136  WITH_EXCEPT_START
# 000138  TO_BOOL
# 000146  POP_JUMP_IF_TRUE 1 (to 152)
# 000150  RERAISE 2
# 000152  POP_TOP
# 000154  POP_EXCEPT
# 000156  POP_TOP
# 000158  POP_TOP
# 000160  JUMP_BACKWARD_NO_INTERRUPT 41 (to 80)
# 000162  COPY 3
# 000164  POP_EXCEPT
# 000166  RERAISE 1
# exception table: 31 encoded bytes (validated)
# exception bytes +0: 89 01 41 03 03 8b 07 2f 02 92 0e 41 03 03 af 11
# exception bytes +16: 41 00 05 c1 00 03 41 03 03 c1 03 0a 41 11 07
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def imported(value):
    return (None or backend.transform)(value)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def safe(value):
    return value + 1
