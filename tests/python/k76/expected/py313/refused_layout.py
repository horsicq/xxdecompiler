# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Compiler-made counterparts that differ from handler_layout.py in one layout fact.\x0a\x0aEach function compiles to the same ordinary instructions and exception-table\x0arows as a spelling the reducers would choose, except for the fact named in\x0aits comment. Compile-only fixture: nothing here is executed by the tests.\x0a'
def else_comprehension(items, first, second):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception handler block precedes an earlier source block: else suite or continuation ownership is not proven
    ...
    # CPython 3.13, first line 13; 132 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (first)
    # 000006  PUSH_NULL
    # 000008  LOAD_CONST 1 (0)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (items)
    # 000022  GET_ITER
    # 000024  LOAD_FAST_AND_CLEAR 3 (item)
    # 000026  SWAP 2
    # 000028  BUILD_LIST 0
    # 000030  SWAP 2
    # 000032  GET_ITER
    # 000034  FOR_ITER 13 (to 64)
    # 000038  STORE_FAST_LOAD_FAST 51 (item, item)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_TRUE 2 (to 56)
    # 000052  JUMP_BACKWARD 11 (to 34)
    # 000056  LOAD_FAST 3 (item)
    # 000058  LIST_APPEND 2
    # 000060  JUMP_BACKWARD 15 (to 34)
    # 000064  END_FOR
    # 000066  POP_TOP
    # 000068  STORE_FAST 4 (kept)
    # 000070  STORE_FAST 3 (item)
    # 000072  RETURN_CONST 3 (9)
    # 000074  SWAP 2
    # 000076  POP_TOP
    # 000078  SWAP 2
    # 000080  STORE_FAST 3 (item)
    # 000082  RERAISE 0
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 0 (ValueError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 11 (to 124)
    # 000102  POP_TOP
    # 000104  LOAD_FAST 2 (second)
    # 000106  PUSH_NULL
    # 000108  LOAD_CONST 2 (1)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  POP_EXCEPT
    # 000122  RETURN_CONST 3 (9)
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 2a 00 8e 0a 25 04 9c 06 25 04 aa 12 3f 03
    # exception bytes +16: be 01 3f 03
class Pager:
    def __call__(self):
        # FALLBACK code object 3; creation site recovered; body unavailable
        # try/except region, exit continuation or exact handler cleanup is not proven
        ...
        # CPython 3.13, first line 26; 294 code bytes
        # 000000  RESUME 0
        # 000002  LOAD_FAST 0 (self)
        # 000004  LOAD_ATTR 1 (setup + NULL|self)
        # 000024  CALL 0
        # 000032  POP_TOP
        # 000034  LOAD_CONST 1 (more)
        # 000036  STORE_FAST 1 (prompt)
        # 000038  LOAD_CONST 2 (0)
        # 000040  STORE_FAST 2 (line)
        # 000042  NOP
        # 000044  NOP
        # 000046  LOAD_GLOBAL 3 (range + NULL)
        # 000056  LOAD_FAST_LOAD_FAST 34 (line, line)
        # 000058  LOAD_FAST 0 (self)
        # 000060  LOAD_ATTR 4 (size)
        # 000080  BINARY_OP 0 (+)
        # 000084  CALL 2
        # 000092  GET_ITER
        # 000094  FOR_ITER 27 (to 152)
        # 000098  STORE_FAST 3 (index)
        # 000100  LOAD_GLOBAL 7 (print + NULL)
        # 000110  LOAD_FAST 0 (self)
        # 000112  LOAD_ATTR 8 (lines)
        # 000132  LOAD_FAST 3 (index)
        # 000134  BINARY_SUBSCR
        # 000138  CALL 1
        # 000146  POP_TOP
        # 000148  JUMP_BACKWARD 29 (to 94)
        # 000152  END_FOR
        # 000154  POP_TOP
        # 000156  LOAD_FAST_LOAD_FAST 32 (line, self)
        # 000158  LOAD_ATTR 4 (size)
        # 000178  BINARY_OP 13 (+=)
        # 000182  STORE_FAST 2 (line)
        # 000184  LOAD_CONST 0 (None)
        # 000186  STORE_FAST 4 (key)
        # 000188  LOAD_FAST 4 (key)
        # 000190  POP_JUMP_IF_NOT_NONE 24 (to 242)
        # 000194  LOAD_GLOBAL 11 (input + NULL)
        # 000204  LOAD_FAST 1 (prompt)
        # 000206  CALL 1
        # 000214  STORE_FAST 4 (key)
        # 000216  LOAD_FAST 4 (key)
        # 000218  LOAD_CONST 3 (<marshal kind 14, count 2>)
        # 000220  CONTAINS_OP 1
        # 000224  POP_JUMP_IF_FALSE 2 (to 232)
        # 000228  LOAD_CONST 0 (None)
        # 000230  STORE_FAST 4 (key)
        # 000232  LOAD_FAST 4 (key)
        # 000234  POP_JUMP_IF_NOT_NONE 2 (to 242)
        # 000238  JUMP_BACKWARD 24 (to 194)
        # 000242  LOAD_FAST 4 (key)
        # 000244  LOAD_CONST 4 (q)
        # 000246  COMPARE_OP 88 (bool(==))
        # 000250  POP_JUMP_IF_FALSE 1 (to 256)
        # 000254  RETURN_CONST 0 (None)
        # 000256  NOP
        # 000258  JUMP_BACKWARD 109 (to 44)
        # 000262  PUSH_EXC_INFO
        # 000264  LOAD_GLOBAL 12 (IndexError)
        # 000274  CHECK_EXC_MATCH
        # 000276  POP_JUMP_IF_FALSE 3 (to 286)
        # 000280  POP_TOP
        # 000282  POP_EXCEPT
        # 000284  RETURN_CONST 0 (None)
        # 000286  RERAISE 0
        # 000288  COPY 3
        # 000290  POP_EXCEPT
        # 000292  RERAISE 1
        # exception table: 17 encoded bytes (validated)
        # exception bytes +0: 97 37 42 03 00 c2 03 0a 42 10 03 c2 0f 01 42 10
        # exception bytes +16: 03
