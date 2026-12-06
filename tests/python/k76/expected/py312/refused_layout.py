# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Compiler-made counterparts that differ from handler_layout.py in one layout fact.\x0a\x0aEach function compiles to the same ordinary instructions and exception-table\x0arows as a spelling the reducers would choose, except for the fact named in\x0aits comment. Compile-only fixture: nothing here is executed by the tests.\x0a'
def else_comprehension(items, first, second):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception handler block precedes an earlier source block: else suite or continuation ownership is not proven
    ...
    # CPython 3.12, first line 13; 114 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 1 (first)
    # 000008  LOAD_CONST 1 (0)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (items)
    # 000022  GET_ITER
    # 000024  LOAD_FAST_AND_CLEAR 3 (item)
    # 000026  SWAP 2
    # 000028  BUILD_LIST 0
    # 000030  SWAP 2
    # 000032  FOR_ITER 7 (to 50)
    # 000036  STORE_FAST 3 (item)
    # 000038  LOAD_FAST 3 (item)
    # 000040  POP_JUMP_IF_TRUE 1 (to 44)
    # 000042  JUMP_BACKWARD 6 (to 32)
    # 000044  LOAD_FAST 3 (item)
    # 000046  LIST_APPEND 2
    # 000048  JUMP_BACKWARD 9 (to 32)
    # 000050  END_FOR
    # 000052  STORE_FAST 4 (kept)
    # 000054  STORE_FAST 3 (item)
    # 000056  RETURN_CONST 3 (9)
    # 000058  SWAP 2
    # 000060  POP_TOP
    # 000062  SWAP 2
    # 000064  STORE_FAST 3 (item)
    # 000066  RERAISE 0
    # 000068  PUSH_EXC_INFO
    # 000070  LOAD_GLOBAL 0 (ValueError)
    # 000080  CHECK_EXC_MATCH
    # 000082  POP_JUMP_IF_FALSE 11 (to 106)
    # 000084  POP_TOP
    # 000086  PUSH_NULL
    # 000088  LOAD_FAST 2 (second)
    # 000090  LOAD_CONST 2 (1)
    # 000092  CALL 1
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  RETURN_CONST 3 (9)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 22 00 8e 07 1d 04 96 04 1d 04 a2 11 36 03
    # exception bytes +16: b5 01 36 03
class Pager:
    def __call__(self):
        # FALLBACK code object 3; creation site recovered; body unavailable
        # try/except region, exit continuation or exact handler cleanup is not proven
        ...
        # CPython 3.12, first line 26; 278 code bytes
        # 000000  RESUME 0
        # 000002  LOAD_FAST 0 (self)
        # 000004  LOAD_ATTR 1 (NULL|self + setup)
        # 000024  CALL 0
        # 000032  POP_TOP
        # 000034  LOAD_CONST 1 (more)
        # 000036  STORE_FAST 1 (prompt)
        # 000038  LOAD_CONST 2 (0)
        # 000040  STORE_FAST 2 (line)
        # 000042  NOP
        # 000044  NOP
        # 000046  LOAD_GLOBAL 3 (NULL + range)
        # 000056  LOAD_FAST 2 (line)
        # 000058  LOAD_FAST 2 (line)
        # 000060  LOAD_FAST 0 (self)
        # 000062  LOAD_ATTR 4 (size)
        # 000082  BINARY_OP 0 (+)
        # 000086  CALL 2
        # 000094  GET_ITER
        # 000096  FOR_ITER 26 (to 152)
        # 000100  STORE_FAST 3 (index)
        # 000102  LOAD_GLOBAL 7 (NULL + print)
        # 000112  LOAD_FAST 0 (self)
        # 000114  LOAD_ATTR 8 (lines)
        # 000134  LOAD_FAST 3 (index)
        # 000136  BINARY_SUBSCR
        # 000140  CALL 1
        # 000148  POP_TOP
        # 000150  JUMP_BACKWARD 28 (to 96)
        # 000152  END_FOR
        # 000154  NOP
        # 000156  LOAD_FAST 2 (line)
        # 000158  LOAD_FAST 0 (self)
        # 000160  LOAD_ATTR 4 (size)
        # 000180  BINARY_OP 13 (+=)
        # 000184  STORE_FAST 2 (line)
        # 000186  LOAD_CONST 0 (None)
        # 000188  STORE_FAST 4 (key)
        # 000190  LOAD_FAST 4 (key)
        # 000192  POP_JUMP_IF_NOT_NONE 20 (to 234)
        # 000194  LOAD_GLOBAL 11 (NULL + input)
        # 000204  LOAD_FAST 1 (prompt)
        # 000206  CALL 1
        # 000214  STORE_FAST 4 (key)
        # 000216  LOAD_FAST 4 (key)
        # 000218  LOAD_CONST 3 (<marshal kind 14, count 2>)
        # 000220  CONTAINS_OP 1
        # 000222  POP_JUMP_IF_FALSE 2 (to 228)
        # 000224  LOAD_CONST 0 (None)
        # 000226  STORE_FAST 4 (key)
        # 000228  LOAD_FAST 4 (key)
        # 000230  POP_JUMP_IF_NOT_NONE 1 (to 234)
        # 000232  JUMP_BACKWARD 20 (to 194)
        # 000234  LOAD_FAST 4 (key)
        # 000236  LOAD_CONST 4 (q)
        # 000238  COMPARE_OP 40 (==)
        # 000242  POP_JUMP_IF_FALSE 1 (to 246)
        # 000244  RETURN_CONST 0 (None)
        # 000246  JUMP_BACKWARD 102 (to 44)
        # 000248  PUSH_EXC_INFO
        # 000250  LOAD_GLOBAL 12 (IndexError)
        # 000260  CHECK_EXC_MATCH
        # 000262  POP_JUMP_IF_FALSE 3 (to 270)
        # 000264  POP_TOP
        # 000266  POP_EXCEPT
        # 000268  RETURN_CONST 0 (None)
        # 000270  RERAISE 0
        # 000272  COPY 3
        # 000274  POP_EXCEPT
        # 000276  RERAISE 1
        # exception table: 17 encoded bytes (validated)
        # exception bytes +0: 97 36 41 3c 00 c1 3c 09 42 08 03 c2 07 01 42 08
        # exception bytes +16: 03
