# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Handler block placement, try-end markers and else/continuation ownership.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def pop_until_live(queue):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.12, first line 9; 98 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (queue)
    # 000008  LOAD_ATTR 1 (NULL|self + pop)
    # 000028  CALL 0
    # 000036  STORE_FAST 1 (item)
    # 000038  LOAD_FAST 1 (item)
    # 000040  POP_JUMP_IF_NONE 2 (to 46)
    # 000042  LOAD_FAST 1 (item)
    # 000044  RETURN_VALUE
    # 000046  JUMP_BACKWARD 22 (to 4)
    # 000048  PUSH_EXC_INFO
    # 000050  LOAD_GLOBAL 2 (KeyError)
    # 000060  CHECK_EXC_MATCH
    # 000062  POP_JUMP_IF_FALSE 13 (to 90)
    # 000064  POP_TOP
    # 000066  LOAD_GLOBAL 3 (NULL + KeyError)
    # 000076  LOAD_CONST 1 (empty)
    # 000078  CALL 1
    # 000086  LOAD_CONST 0 (None)
    # 000088  RAISE_VARARGS 2
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 10 18 00 98 16 2e 03
def drain(queue, effect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.12, first line 19; 90 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (queue)
    # 000008  LOAD_ATTR 1 (NULL|self + get)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (item)
    # 000038  LOAD_FAST 2 (item)
    # 000040  POP_JUMP_IF_NONE 8 (to 58)
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 1 (effect)
    # 000046  LOAD_FAST 2 (item)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_BACKWARD 28 (to 4)
    # 000060  PUSH_EXC_INFO
    # 000062  LOAD_GLOBAL 2 (LookupError)
    # 000072  CHECK_EXC_MATCH
    # 000074  POP_JUMP_IF_FALSE 3 (to 82)
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  RETURN_CONST 0 (None)
    # 000082  RERAISE 0
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 10 1e 00 9e 09 2a 03 a9 01 2a 03
def drain_else(queue, effect):
    while True:
        try:
            item = queue.get()
        except LookupError:
            return None
        effect(item)
def drain_then_leave(queue, effect):
    while True:
        try:
            item = queue.get()
        except LookupError:
            return 3
        effect(item)
def pages(view, show, prompt):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # try-end line marker would be respelled as a source pass
    ...
    # CPython 3.12, first line 49; 212 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 1 (0)
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (NULL + range)
    # 000020  LOAD_FAST 3 (line)
    # 000022  LOAD_FAST 3 (line)
    # 000024  LOAD_FAST 0 (view)
    # 000026  LOAD_ATTR 2 (size)
    # 000046  BINARY_OP 0 (+)
    # 000050  CALL 2
    # 000058  GET_ITER
    # 000060  FOR_ITER 23 (to 110)
    # 000064  STORE_FAST 4 (index)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST 1 (show)
    # 000070  LOAD_FAST 0 (view)
    # 000072  LOAD_ATTR 4 (lines)
    # 000092  LOAD_FAST 4 (index)
    # 000094  BINARY_SUBSCR
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  JUMP_BACKWARD 25 (to 60)
    # 000110  END_FOR
    # 000112  NOP
    # 000114  LOAD_FAST 3 (line)
    # 000116  LOAD_FAST 0 (view)
    # 000118  LOAD_ATTR 2 (size)
    # 000138  BINARY_OP 13 (+=)
    # 000142  STORE_FAST 3 (line)
    # 000144  PUSH_NULL
    # 000146  LOAD_FAST 1 (show)
    # 000148  LOAD_FAST 2 (prompt)
    # 000150  CALL 1
    # 000158  POP_JUMP_IF_FALSE 1 (to 162)
    # 000160  JUMP_FORWARD 1 (to 164)
    # 000162  JUMP_BACKWARD 78 (to 8)
    # 000164  PUSH_NULL
    # 000166  LOAD_FAST 1 (show)
    # 000168  LOAD_FAST 3 (line)
    # 000170  CALL 1
    # 000178  POP_TOP
    # 000180  RETURN_CONST 2 (5)
    # 000182  PUSH_EXC_INFO
    # 000184  LOAD_GLOBAL 6 (IndexError)
    # 000194  CHECK_EXC_MATCH
    # 000196  POP_JUMP_IF_FALSE 3 (to 204)
    # 000198  POP_TOP
    # 000200  POP_EXCEPT
    # 000202  JUMP_BACKWARD 20 (to 164)
    # 000204  RERAISE 0
    # 000206  COPY 3
    # 000208  POP_EXCEPT
    # 000210  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 33 41 1b 00 c1 1b 09 41 27 03 c1 26 01 41 27
    # exception bytes +16: 03
def pages_else(view, show, prompt):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # try-end line marker would be respelled as a source pass
    ...
    # CPython 3.12, first line 64; 212 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 1 (0)
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (NULL + range)
    # 000020  LOAD_FAST 3 (line)
    # 000022  LOAD_FAST 3 (line)
    # 000024  LOAD_FAST 0 (view)
    # 000026  LOAD_ATTR 2 (size)
    # 000046  BINARY_OP 0 (+)
    # 000050  CALL 2
    # 000058  GET_ITER
    # 000060  FOR_ITER 23 (to 110)
    # 000064  STORE_FAST 4 (index)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST 1 (show)
    # 000070  LOAD_FAST 0 (view)
    # 000072  LOAD_ATTR 4 (lines)
    # 000092  LOAD_FAST 4 (index)
    # 000094  BINARY_SUBSCR
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  JUMP_BACKWARD 25 (to 60)
    # 000110  END_FOR
    # 000112  NOP
    # 000114  LOAD_FAST 3 (line)
    # 000116  LOAD_FAST 0 (view)
    # 000118  LOAD_ATTR 2 (size)
    # 000138  BINARY_OP 13 (+=)
    # 000142  STORE_FAST 3 (line)
    # 000144  PUSH_NULL
    # 000146  LOAD_FAST 1 (show)
    # 000148  LOAD_FAST 2 (prompt)
    # 000150  CALL 1
    # 000158  POP_JUMP_IF_FALSE 1 (to 162)
    # 000160  JUMP_FORWARD 1 (to 164)
    # 000162  JUMP_BACKWARD 78 (to 8)
    # 000164  PUSH_NULL
    # 000166  LOAD_FAST 1 (show)
    # 000168  LOAD_FAST 3 (line)
    # 000170  CALL 1
    # 000178  POP_TOP
    # 000180  RETURN_CONST 2 (5)
    # 000182  PUSH_EXC_INFO
    # 000184  LOAD_GLOBAL 6 (IndexError)
    # 000194  CHECK_EXC_MATCH
    # 000196  POP_JUMP_IF_FALSE 3 (to 204)
    # 000198  POP_TOP
    # 000200  POP_EXCEPT
    # 000202  JUMP_BACKWARD 20 (to 164)
    # 000204  RERAISE 0
    # 000206  COPY 3
    # 000208  POP_EXCEPT
    # 000210  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 33 41 1b 00 c1 1b 09 41 27 03 c1 26 01 41 27
    # exception bytes +16: 03
def pages_return(view, show, prompt):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.12, first line 80; 194 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 1 (0)
    # 000004  STORE_FAST 3 (line)
    # 000006  NOP
    # 000008  NOP
    # 000010  LOAD_GLOBAL 1 (NULL + range)
    # 000020  LOAD_FAST 3 (line)
    # 000022  LOAD_FAST 3 (line)
    # 000024  LOAD_FAST 0 (view)
    # 000026  LOAD_ATTR 2 (size)
    # 000046  BINARY_OP 0 (+)
    # 000050  CALL 2
    # 000058  GET_ITER
    # 000060  FOR_ITER 23 (to 110)
    # 000064  STORE_FAST 4 (index)
    # 000066  PUSH_NULL
    # 000068  LOAD_FAST 1 (show)
    # 000070  LOAD_FAST 0 (view)
    # 000072  LOAD_ATTR 4 (lines)
    # 000092  LOAD_FAST 4 (index)
    # 000094  BINARY_SUBSCR
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  JUMP_BACKWARD 25 (to 60)
    # 000110  END_FOR
    # 000112  NOP
    # 000114  LOAD_FAST 3 (line)
    # 000116  LOAD_FAST 0 (view)
    # 000118  LOAD_ATTR 2 (size)
    # 000138  BINARY_OP 13 (+=)
    # 000142  STORE_FAST 3 (line)
    # 000144  PUSH_NULL
    # 000146  LOAD_FAST 1 (show)
    # 000148  LOAD_FAST 2 (prompt)
    # 000150  CALL 1
    # 000158  POP_JUMP_IF_FALSE 1 (to 162)
    # 000160  RETURN_CONST 0 (None)
    # 000162  JUMP_BACKWARD 78 (to 8)
    # 000164  PUSH_EXC_INFO
    # 000166  LOAD_GLOBAL 6 (IndexError)
    # 000176  CHECK_EXC_MATCH
    # 000178  POP_JUMP_IF_FALSE 3 (to 186)
    # 000180  POP_TOP
    # 000182  POP_EXCEPT
    # 000184  RETURN_CONST 0 (None)
    # 000186  RERAISE 0
    # 000188  COPY 3
    # 000190  POP_EXCEPT
    # 000192  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 85 33 41 12 00 c1 12 09 41 1e 03 c1 1d 01 41 1e
    # exception bytes +16: 03
def rows(view, show, starts):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # try-end line marker would be respelled as a source pass
    ...
    # CPython 3.12, first line 93; 176 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (starts)
    # 000004  GET_ITER
    # 000006  FOR_ITER 65 (to 140)
    # 000010  STORE_FAST 3 (line)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (NULL + range)
    # 000024  LOAD_FAST 3 (line)
    # 000026  LOAD_FAST 3 (line)
    # 000028  LOAD_FAST 0 (view)
    # 000030  LOAD_ATTR 2 (size)
    # 000050  BINARY_OP 0 (+)
    # 000054  CALL 2
    # 000062  GET_ITER
    # 000064  FOR_ITER 23 (to 114)
    # 000068  STORE_FAST 4 (index)
    # 000070  PUSH_NULL
    # 000072  LOAD_FAST 1 (show)
    # 000074  LOAD_FAST 0 (view)
    # 000076  LOAD_ATTR 4 (lines)
    # 000096  LOAD_FAST 4 (index)
    # 000098  BINARY_SUBSCR
    # 000102  CALL 1
    # 000110  POP_TOP
    # 000112  JUMP_BACKWARD 25 (to 64)
    # 000114  END_FOR
    # 000116  NOP
    # 000118  PUSH_NULL
    # 000120  LOAD_FAST 1 (show)
    # 000122  LOAD_FAST 3 (line)
    # 000124  CALL 1
    # 000132  POP_JUMP_IF_TRUE 1 (to 136)
    # 000134  JUMP_BACKWARD 65 (to 6)
    # 000136  POP_TOP
    # 000138  RETURN_CONST 0 (None)
    # 000140  END_FOR
    # 000142  RETURN_CONST 0 (None)
    # 000144  PUSH_EXC_INFO
    # 000146  LOAD_GLOBAL 6 (IndexError)
    # 000156  CHECK_EXC_MATCH
    # 000158  POP_JUMP_IF_FALSE 4 (to 168)
    # 000160  POP_TOP
    # 000162  POP_EXCEPT
    # 000164  POP_TOP
    # 000166  RETURN_CONST 0 (None)
    # 000168  RERAISE 0
    # 000170  COPY 3
    # 000172  POP_EXCEPT
    # 000174  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 87 33 41 08 02 c1 08 09 41 15 05 c1 14 01 41 15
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
    # inlined comprehension in try continuation has unproven cleanup placement
    ...
    # CPython 3.12, first line 114; 114 code bytes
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
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (ValueError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 11 (to 96)
    # 000074  POP_TOP
    # 000076  PUSH_NULL
    # 000078  LOAD_FAST 2 (second)
    # 000080  LOAD_CONST 2 (1)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  RETURN_CONST 3 (9)
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # 000104  SWAP 2
    # 000106  POP_TOP
    # 000108  SWAP 2
    # 000110  STORE_FAST 3 (item)
    # 000112  RERAISE 0
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 1d 00 8e 07 34 04 96 04 34 04 9d 11 31 03
    # exception bytes +16: b0 01 31 03
