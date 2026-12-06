# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Compiler-made counterparts that differ from handler_layout.py in one layout fact.\x0a\x0aEach function compiles to the same ordinary instructions and exception-table\x0arows as a spelling the reducers would choose, except for the fact named in\x0aits comment. Compile-only fixture: nothing here is executed by the tests.\x0a'
def else_comprehension(items, first, second):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 20)
    ...
    # CPython 3.14, first line 13; 138 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 1 (first)
    # 000006  PUSH_NULL
    # 000008  LOAD_SMALL_INT 0
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST_BORROW 0 (items)
    # 000022  GET_ITER
    # 000024  LOAD_FAST_AND_CLEAR 3 (item)
    # 000026  SWAP 2
    # 000028  BUILD_LIST 0
    # 000030  SWAP 2
    # 000032  FOR_ITER 14 (to 64)
    # 000036  STORE_FAST_LOAD_FAST 51 (item, item)
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_TRUE 3 (to 56)
    # 000050  NOT_TAKEN
    # 000052  JUMP_BACKWARD 12 (to 32)
    # 000056  LOAD_FAST_BORROW 3 (item)
    # 000058  LIST_APPEND 2
    # 000060  JUMP_BACKWARD 16 (to 32)
    # 000064  END_FOR
    # 000066  POP_ITER
    # 000068  STORE_FAST 4 (kept)
    # 000070  STORE_FAST 3 (item)
    # 000072  LOAD_SMALL_INT 9
    # 000074  RETURN_VALUE
    # 000076  SWAP 2
    # 000078  POP_TOP
    # 000080  SWAP 2
    # 000082  STORE_FAST 3 (item)
    # 000084  RERAISE 0
    # 000086  PUSH_EXC_INFO
    # 000088  LOAD_GLOBAL 0 (ValueError)
    # 000098  CHECK_EXC_MATCH
    # 000100  POP_JUMP_IF_FALSE 13 (to 130)
    # 000104  NOT_TAKEN
    # 000106  POP_TOP
    # 000108  LOAD_FAST 2 (second)
    # 000110  PUSH_NULL
    # 000112  LOAD_SMALL_INT 1
    # 000114  CALL 1
    # 000122  POP_TOP
    # 000124  POP_EXCEPT
    # 000126  LOAD_SMALL_INT 9
    # 000128  RETURN_VALUE
    # 000130  RERAISE 0
    # 000132  COPY 3
    # 000134  POP_EXCEPT
    # 000136  RERAISE 1
    # exception table: 23 encoded bytes (validated)
    # exception bytes +0: 82 08 2b 00 8e 09 26 04 9c 06 26 04 ab 13 41 02
    # exception bytes +16: 03 c1 01 01 41 02 03
class Pager:
    def __call__(self):
        # FALLBACK code object 3; creation site recovered; body unavailable
        # try/except region, exit continuation or exact handler cleanup is not proven
        ...
        # CPython 3.14, first line 26; 326 code bytes
        # 000000  RESUME 0
        # 000002  LOAD_FAST_BORROW 0 (self)
        # 000004  LOAD_ATTR 1 (setup + NULL|self)
        # 000024  CALL 0
        # 000032  POP_TOP
        # 000034  LOAD_CONST 0 (more)
        # 000036  STORE_FAST 1 (prompt)
        # 000038  LOAD_SMALL_INT 0
        # 000040  STORE_FAST 2 (line)
        # 000042  NOP
        # 000044  NOP
        # 000046  LOAD_GLOBAL 3 (range + NULL)
        # 000056  LOAD_FAST_BORROW_LOAD_FAST_BORROW 34 (line, line)
        # 000058  LOAD_FAST_BORROW 0 (self)
        # 000060  LOAD_ATTR 4 (size)
        # 000080  BINARY_OP 0 (+)
        # 000092  CALL 2
        # 000100  GET_ITER
        # 000102  FOR_ITER 31 (to 168)
        # 000106  STORE_FAST 3 (index)
        # 000108  LOAD_GLOBAL 7 (print + NULL)
        # 000118  LOAD_FAST_BORROW 0 (self)
        # 000120  LOAD_ATTR 8 (lines)
        # 000140  LOAD_FAST_BORROW 3 (index)
        # 000142  BINARY_OP 26 ([])
        # 000154  CALL 1
        # 000162  POP_TOP
        # 000164  JUMP_BACKWARD 33 (to 102)
        # 000168  END_FOR
        # 000170  POP_ITER
        # 000172  LOAD_FAST_BORROW_LOAD_FAST_BORROW 32 (line, self)
        # 000174  LOAD_ATTR 4 (size)
        # 000194  BINARY_OP 13 (+=)
        # 000206  STORE_FAST 2 (line)
        # 000208  LOAD_CONST 1 (None)
        # 000210  STORE_FAST 4 (key)
        # 000212  LOAD_FAST_BORROW 4 (key)
        # 000214  POP_JUMP_IF_NOT_NONE 25 (to 268)
        # 000218  NOT_TAKEN
        # 000220  LOAD_GLOBAL 11 (input + NULL)
        # 000230  LOAD_FAST_BORROW 1 (prompt)
        # 000232  CALL 1
        # 000240  STORE_FAST 4 (key)
        # 000242  LOAD_FAST_BORROW 4 (key)
        # 000244  LOAD_CONST 3 (<marshal kind 14, count 2>)
        # 000246  CONTAINS_OP 1 (not in)
        # 000250  POP_JUMP_IF_TRUE 3 (to 260)
        # 000254  NOT_TAKEN
        # 000256  JUMP_BACKWARD 24 (to 212)
        # 000260  LOAD_CONST 1 (None)
        # 000262  STORE_FAST 4 (key)
        # 000264  JUMP_BACKWARD 28 (to 212)
        # 000268  LOAD_FAST_BORROW 4 (key)
        # 000270  LOAD_CONST 2 (q)
        # 000272  COMPARE_OP 88 (bool(==))
        # 000276  POP_JUMP_IF_FALSE 3 (to 286)
        # 000280  NOT_TAKEN
        # 000282  LOAD_CONST 1 (None)
        # 000284  RETURN_VALUE
        # 000286  JUMP_BACKWARD 124 (to 42)
        # 000290  PUSH_EXC_INFO
        # 000292  LOAD_GLOBAL 12 (IndexError)
        # 000302  CHECK_EXC_MATCH
        # 000304  POP_JUMP_IF_FALSE 5 (to 318)
        # 000308  NOT_TAKEN
        # 000310  POP_TOP
        # 000312  POP_EXCEPT
        # 000314  LOAD_CONST 1 (None)
        # 000316  RETURN_VALUE
        # 000318  RERAISE 0
        # 000320  COPY 3
        # 000322  POP_EXCEPT
        # 000324  RERAISE 1
        # exception table: 17 encoded bytes (validated)
        # exception bytes +0: 97 3f 42 11 00 c2 11 0b 42 20 03 c2 1f 01 42 20
        # exception bytes +16: 03
