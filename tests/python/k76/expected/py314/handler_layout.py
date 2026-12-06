# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Handler block placement, try-end markers and else/continuation ownership.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def pop_until_live(queue):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 9; 108 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST_BORROW 0 (queue)
    # 000008  LOAD_ATTR 1 (pop + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 1 (item)
    # 000038  LOAD_FAST 1 (item)
    # 000040  POP_JUMP_IF_NOT_NONE 3 (to 50)
    # 000044  NOT_TAKEN
    # 000046  JUMP_BACKWARD 24 (to 2)
    # 000050  LOAD_FAST 1 (item)
    # 000052  RETURN_VALUE
    # 000054  PUSH_EXC_INFO
    # 000056  LOAD_GLOBAL 2 (KeyError)
    # 000066  CHECK_EXC_MATCH
    # 000068  POP_JUMP_IF_FALSE 14 (to 100)
    # 000072  NOT_TAKEN
    # 000074  POP_TOP
    # 000076  LOAD_GLOBAL 3 (KeyError + NULL)
    # 000086  LOAD_CONST 1 (empty)
    # 000088  CALL 1
    # 000096  LOAD_CONST 2 (None)
    # 000098  RAISE_VARARGS 2
    # 000100  RERAISE 0
    # 000102  COPY 3
    # 000104  POP_EXCEPT
    # 000106  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 10 1b 00 9b 18 33 03
def drain(queue, effect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.14, first line 19; 106 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST_BORROW 0 (queue)
    # 000008  LOAD_ATTR 1 (get + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (item)
    # 000038  LOAD_FAST 2 (item)
    # 000040  POP_JUMP_IF_NOT_NONE 3 (to 50)
    # 000044  NOT_TAKEN
    # 000046  JUMP_BACKWARD 24 (to 2)
    # 000050  LOAD_FAST 1 (effect)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 2 (item)
    # 000056  CALL 1
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 34 (to 2)
    # 000070  PUSH_EXC_INFO
    # 000072  LOAD_GLOBAL 2 (LookupError)
    # 000082  CHECK_EXC_MATCH
    # 000084  POP_JUMP_IF_FALSE 5 (to 98)
    # 000088  NOT_TAKEN
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  LOAD_CONST 1 (None)
    # 000096  RETURN_VALUE
    # 000098  RERAISE 0
    # 000100  COPY 3
    # 000102  POP_EXCEPT
    # 000104  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 23 00 a3 0b 32 03 b1 01 32 03
def drain_else(queue, effect):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.14, first line 29; 94 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST_BORROW 0 (queue)
    # 000008  LOAD_ATTR 1 (get + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (item)
    # 000038  LOAD_FAST_BORROW 1 (effect)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST_BORROW 2 (item)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  JUMP_BACKWARD 28 (to 2)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 2 (LookupError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 5 (to 86)
    # 000076  NOT_TAKEN
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  LOAD_CONST 1 (None)
    # 000084  RETURN_VALUE
    # 000086  RERAISE 0
    # 000088  COPY 3
    # 000090  POP_EXCEPT
    # 000092  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 1d 00 9d 0b 2c 03 ab 01 2c 03
def drain_then_leave(queue, effect):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.14, first line 39; 94 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST_BORROW 0 (queue)
    # 000008  LOAD_ATTR 1 (get + NULL|self)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (item)
    # 000038  LOAD_FAST 1 (effect)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST 2 (item)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  JUMP_BACKWARD 28 (to 2)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 2 (LookupError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 5 (to 86)
    # 000076  NOT_TAKEN
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  LOAD_SMALL_INT 3
    # 000084  RETURN_VALUE
    # 000086  RERAISE 0
    # 000088  COPY 3
    # 000090  POP_EXCEPT
    # 000092  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 1d 00 9d 0b 2c 03 ab 01 2c 03
def pages(view, show, prompt):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 49; 256 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_SMALL_INT 0
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (range + NULL)
    # 000020  LOAD_FAST_BORROW_LOAD_FAST_BORROW 51 (line, line)
    # 000022  LOAD_FAST_BORROW 0 (view)
    # 000024  LOAD_ATTR 2 (size)
    # 000044  BINARY_OP 0 (+)
    # 000056  CALL 2
    # 000064  GET_ITER
    # 000066  FOR_ITER 28 (to 126)
    # 000070  STORE_FAST 4 (index)
    # 000072  LOAD_FAST_BORROW 1 (show)
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST_BORROW 0 (view)
    # 000078  LOAD_ATTR 4 (lines)
    # 000098  LOAD_FAST_BORROW 4 (index)
    # 000100  BINARY_OP 26 ([])
    # 000112  CALL 1
    # 000120  POP_TOP
    # 000122  JUMP_BACKWARD 30 (to 66)
    # 000126  END_FOR
    # 000128  POP_ITER
    # 000130  LOAD_FAST_LOAD_FAST 48 (line, view)
    # 000132  LOAD_ATTR 2 (size)
    # 000152  BINARY_OP 13 (+=)
    # 000164  STORE_FAST 3 (line)
    # 000166  LOAD_FAST 1 (show)
    # 000168  PUSH_NULL
    # 000170  LOAD_FAST 2 (prompt)
    # 000172  CALL 1
    # 000180  TO_BOOL
    # 000188  POP_JUMP_IF_TRUE 3 (to 198)
    # 000192  NOT_TAKEN
    # 000194  JUMP_BACKWARD 96 (to 6)
    # 000198  NOP
    # 000200  LOAD_FAST 1 (show)
    # 000202  PUSH_NULL
    # 000204  LOAD_FAST 3 (line)
    # 000206  CALL 1
    # 000214  POP_TOP
    # 000216  LOAD_SMALL_INT 5
    # 000218  RETURN_VALUE
    # 000220  PUSH_EXC_INFO
    # 000222  LOAD_GLOBAL 6 (IndexError)
    # 000232  CHECK_EXC_MATCH
    # 000234  POP_JUMP_IF_FALSE 5 (to 248)
    # 000238  NOT_TAKEN
    # 000240  POP_TOP
    # 000242  POP_EXCEPT
    # 000244  JUMP_BACKWARD 24 (to 200)
    # 000248  RERAISE 0
    # 000250  COPY 3
    # 000252  POP_EXCEPT
    # 000254  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 3c 41 2e 00 c1 2e 0b 41 3d 03 c1 3c 01 41 3d
    # exception bytes +16: 03
def pages_else(view, show, prompt):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 72)
    ...
    # CPython 3.14, first line 64; 256 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_SMALL_INT 0
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (range + NULL)
    # 000020  LOAD_FAST_BORROW_LOAD_FAST_BORROW 51 (line, line)
    # 000022  LOAD_FAST_BORROW 0 (view)
    # 000024  LOAD_ATTR 2 (size)
    # 000044  BINARY_OP 0 (+)
    # 000056  CALL 2
    # 000064  GET_ITER
    # 000066  FOR_ITER 28 (to 126)
    # 000070  STORE_FAST 4 (index)
    # 000072  LOAD_FAST_BORROW 1 (show)
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST_BORROW 0 (view)
    # 000078  LOAD_ATTR 4 (lines)
    # 000098  LOAD_FAST_BORROW 4 (index)
    # 000100  BINARY_OP 26 ([])
    # 000112  CALL 1
    # 000120  POP_TOP
    # 000122  JUMP_BACKWARD 30 (to 66)
    # 000126  END_FOR
    # 000128  POP_ITER
    # 000130  LOAD_FAST_BORROW_LOAD_FAST_BORROW 48 (line, view)
    # 000132  LOAD_ATTR 2 (size)
    # 000152  BINARY_OP 13 (+=)
    # 000164  STORE_FAST 3 (line)
    # 000166  LOAD_FAST_BORROW 1 (show)
    # 000168  PUSH_NULL
    # 000170  LOAD_FAST_BORROW 2 (prompt)
    # 000172  CALL 1
    # 000180  TO_BOOL
    # 000188  POP_JUMP_IF_FALSE 2 (to 196)
    # 000192  NOT_TAKEN
    # 000194  JUMP_FORWARD 2 (to 200)
    # 000196  JUMP_BACKWARD 97 (to 6)
    # 000200  LOAD_FAST_BORROW 1 (show)
    # 000202  PUSH_NULL
    # 000204  LOAD_FAST_BORROW 3 (line)
    # 000206  CALL 1
    # 000214  POP_TOP
    # 000216  LOAD_SMALL_INT 5
    # 000218  RETURN_VALUE
    # 000220  PUSH_EXC_INFO
    # 000222  LOAD_GLOBAL 6 (IndexError)
    # 000232  CHECK_EXC_MATCH
    # 000234  POP_JUMP_IF_FALSE 5 (to 248)
    # 000238  NOT_TAKEN
    # 000240  POP_TOP
    # 000242  POP_EXCEPT
    # 000244  JUMP_BACKWARD 24 (to 200)
    # 000248  RERAISE 0
    # 000250  COPY 3
    # 000252  POP_EXCEPT
    # 000254  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 3c 41 2e 00 c1 2e 0b 41 3d 03 c1 3c 01 41 3d
    # exception bytes +16: 03
def pages_return(view, show, prompt):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 80; 238 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_SMALL_INT 0
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (range + NULL)
    # 000020  LOAD_FAST_BORROW_LOAD_FAST_BORROW 51 (line, line)
    # 000022  LOAD_FAST_BORROW 0 (view)
    # 000024  LOAD_ATTR 2 (size)
    # 000044  BINARY_OP 0 (+)
    # 000056  CALL 2
    # 000064  GET_ITER
    # 000066  FOR_ITER 28 (to 126)
    # 000070  STORE_FAST 4 (index)
    # 000072  LOAD_FAST_BORROW 1 (show)
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST_BORROW 0 (view)
    # 000078  LOAD_ATTR 4 (lines)
    # 000098  LOAD_FAST_BORROW 4 (index)
    # 000100  BINARY_OP 26 ([])
    # 000112  CALL 1
    # 000120  POP_TOP
    # 000122  JUMP_BACKWARD 30 (to 66)
    # 000126  END_FOR
    # 000128  POP_ITER
    # 000130  LOAD_FAST_LOAD_FAST 48 (line, view)
    # 000132  LOAD_ATTR 2 (size)
    # 000152  BINARY_OP 13 (+=)
    # 000164  STORE_FAST 3 (line)
    # 000166  LOAD_FAST 1 (show)
    # 000168  PUSH_NULL
    # 000170  LOAD_FAST 2 (prompt)
    # 000172  CALL 1
    # 000180  TO_BOOL
    # 000188  POP_JUMP_IF_TRUE 3 (to 198)
    # 000192  NOT_TAKEN
    # 000194  JUMP_BACKWARD 96 (to 6)
    # 000198  LOAD_CONST 1 (None)
    # 000200  RETURN_VALUE
    # 000202  PUSH_EXC_INFO
    # 000204  LOAD_GLOBAL 6 (IndexError)
    # 000214  CHECK_EXC_MATCH
    # 000216  POP_JUMP_IF_FALSE 5 (to 230)
    # 000220  NOT_TAKEN
    # 000222  POP_TOP
    # 000224  POP_EXCEPT
    # 000226  LOAD_CONST 1 (None)
    # 000228  RETURN_VALUE
    # 000230  RERAISE 0
    # 000232  COPY 3
    # 000234  POP_EXCEPT
    # 000236  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 3c 41 25 00 c1 25 0b 41 34 03 c1 33 01 41 34
    # exception bytes +16: 03
def rows(view, show, starts):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 76)
    ...
    # CPython 3.14, first line 93; 218 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 2 (starts)
    # 000004  GET_ITER
    # 000006  FOR_ITER 81 (to 172)
    # 000010  STORE_FAST 3 (line)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (range + NULL)
    # 000024  LOAD_FAST_BORROW_LOAD_FAST_BORROW 51 (line, line)
    # 000026  LOAD_FAST_BORROW 0 (view)
    # 000028  LOAD_ATTR 2 (size)
    # 000048  BINARY_OP 0 (+)
    # 000060  CALL 2
    # 000068  GET_ITER
    # 000070  FOR_ITER 28 (to 130)
    # 000074  STORE_FAST 4 (index)
    # 000076  LOAD_FAST_BORROW 1 (show)
    # 000078  PUSH_NULL
    # 000080  LOAD_FAST_BORROW 0 (view)
    # 000082  LOAD_ATTR 4 (lines)
    # 000102  LOAD_FAST_BORROW 4 (index)
    # 000104  BINARY_OP 26 ([])
    # 000116  CALL 1
    # 000124  POP_TOP
    # 000126  JUMP_BACKWARD 30 (to 70)
    # 000130  END_FOR
    # 000132  POP_ITER
    # 000134  LOAD_FAST 1 (show)
    # 000136  PUSH_NULL
    # 000138  LOAD_FAST 3 (line)
    # 000140  CALL 1
    # 000148  TO_BOOL
    # 000156  POP_JUMP_IF_TRUE 3 (to 166)
    # 000160  NOT_TAKEN
    # 000162  JUMP_BACKWARD 80 (to 6)
    # 000166  POP_TOP
    # 000168  LOAD_CONST 0 (None)
    # 000170  RETURN_VALUE
    # 000172  END_FOR
    # 000174  POP_ITER
    # 000176  LOAD_CONST 0 (None)
    # 000178  RETURN_VALUE
    # 000180  PUSH_EXC_INFO
    # 000182  LOAD_GLOBAL 6 (IndexError)
    # 000192  CHECK_EXC_MATCH
    # 000194  POP_JUMP_IF_FALSE 6 (to 210)
    # 000198  NOT_TAKEN
    # 000200  POP_TOP
    # 000202  POP_EXCEPT
    # 000204  POP_TOP
    # 000206  LOAD_CONST 0 (None)
    # 000208  RETURN_VALUE
    # 000210  RERAISE 0
    # 000212  COPY 3
    # 000214  POP_EXCEPT
    # 000216  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 87 3c 41 1a 02 c1 1a 0b 41 2a 05 c1 29 01 41 2a
    # exception bytes +16: 05
def source_pass_after_try(view, show):
    try:
        show(view)
    except IndexError:
        return 1
    pass
    show(2)
    return 3
def continuation_comprehension(items, first, second):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 20)
    ...
    # CPython 3.14, first line 114; 138 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 1 (first)
    # 000006  PUSH_NULL
    # 000008  LOAD_SMALL_INT 0
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (items)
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
    # 000056  LOAD_FAST 3 (item)
    # 000058  LIST_APPEND 2
    # 000060  JUMP_BACKWARD 16 (to 32)
    # 000064  END_FOR
    # 000066  POP_ITER
    # 000068  STORE_FAST 4 (kept)
    # 000070  STORE_FAST 3 (item)
    # 000072  LOAD_SMALL_INT 9
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 0 (ValueError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 13 (to 120)
    # 000094  NOT_TAKEN
    # 000096  POP_TOP
    # 000098  LOAD_FAST 2 (second)
    # 000100  PUSH_NULL
    # 000102  LOAD_SMALL_INT 1
    # 000104  CALL 1
    # 000112  POP_TOP
    # 000114  POP_EXCEPT
    # 000116  LOAD_SMALL_INT 9
    # 000118  RETURN_VALUE
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # 000128  SWAP 2
    # 000130  POP_TOP
    # 000132  SWAP 2
    # 000134  STORE_FAST 3 (item)
    # 000136  RERAISE 0
    # exception table: 22 encoded bytes (validated)
    # exception bytes +0: 82 08 26 00 8e 09 41 00 04 9c 06 41 00 04 a6 13
    # exception bytes +16: 3d 03 bc 01 3d 03
