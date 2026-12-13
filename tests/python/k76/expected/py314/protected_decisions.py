# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Plain decisions, joins and loop exits in code that also owns a try statement.\x0a\x0aPreservation controls. Several of these bodies stay refused: the plain decision\x0areducers remain closed for code with exception entries (see docs/PYTHON_K76.md).\x0aThe per-release snapshots pin which bodies are recovered; every recovered body\x0amust compare equal. Compile-only fixture: nothing here is executed by the tests.\x0a'
def arm_before_protected_arm(first, second, effect):
    if first:
        effect(1)
        if second:
            raise ValueError
    elif second:
        effect(2)
    else:
        try:
            effect(3)
        except ValueError:
            effect(5)
    effect(4)
def decision_after_try(first, second, effect):
    try:
        effect(0)
    except ValueError:
        effect(1)
    if first and not second:
        effect(2)
        return 4
    if not first:
        if not second:
            effect(3)
    return 4
def assertion_after_try(first, second, effect):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 39; 136 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 2 (effect)
    # 000006  PUSH_NULL
    # 000008  LOAD_SMALL_INT 0
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST_BORROW 0 (first)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 17 (to 68)
    # 000034  NOT_TAKEN
    # 000036  LOAD_FAST_BORROW 1 (second)
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_TRUE 16 (to 82)
    # 000050  NOT_TAKEN
    # 000052  LOAD_FAST_BORROW 2 (effect)
    # 000054  TO_BOOL
    # 000062  POP_JUMP_IF_TRUE 8 (to 82)
    # 000066  NOT_TAKEN
    # 000068  LOAD_COMMON_CONSTANT 0 (AssertionError)
    # 000070  LOAD_CONST 1 (m)
    # 000072  CALL 0
    # 000080  RAISE_VARARGS 1
    # 000082  LOAD_SMALL_INT 4
    # 000084  RETURN_VALUE
    # 000086  PUSH_EXC_INFO
    # 000088  LOAD_GLOBAL 0 (ValueError)
    # 000098  CHECK_EXC_MATCH
    # 000100  POP_JUMP_IF_FALSE 12 (to 128)
    # 000104  NOT_TAKEN
    # 000106  POP_TOP
    # 000108  LOAD_FAST 2 (effect)
    # 000110  PUSH_NULL
    # 000112  LOAD_SMALL_INT 1
    # 000114  CALL 1
    # 000122  POP_TOP
    # 000124  POP_EXCEPT
    # 000126  JUMP_BACKWARD_NO_INTERRUPT 54 (to 20)
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 82 08 2b 00 ab 13 41 01 03 c1 00 01 41 01 03
def guarded_value_tests(first, second, effect):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 48; 146 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 2 (effect)
    # 000006  PUSH_NULL
    # 000008  LOAD_SMALL_INT 0
    # 000010  CALL 1
    # 000018  STORE_FAST 3 (value)
    # 000020  LOAD_FAST_BORROW 3 (value)
    # 000022  POP_JUMP_IF_NONE 17 (to 60)
    # 000026  NOT_TAKEN
    # 000028  LOAD_FAST_BORROW 0 (first)
    # 000030  TO_BOOL
    # 000038  POP_JUMP_IF_FALSE 9 (to 60)
    # 000042  NOT_TAKEN
    # 000044  LOAD_FAST_BORROW 1 (second)
    # 000046  TO_BOOL
    # 000054  POP_JUMP_IF_TRUE 3 (to 64)
    # 000058  NOT_TAKEN
    # 000060  LOAD_SMALL_INT 1
    # 000062  RETURN_VALUE
    # 000064  LOAD_FAST_BORROW 0 (first)
    # 000066  TO_BOOL
    # 000074  POP_JUMP_IF_FALSE 13 (to 104)
    # 000078  NOT_TAKEN
    # 000080  LOAD_FAST_BORROW 1 (second)
    # 000082  TO_BOOL
    # 000090  POP_JUMP_IF_FALSE 3 (to 100)
    # 000094  NOT_TAKEN
    # 000096  LOAD_SMALL_INT 2
    # 000098  RETURN_VALUE
    # 000100  LOAD_SMALL_INT 3
    # 000102  RETURN_VALUE
    # 000104  LOAD_SMALL_INT 4
    # 000106  RETURN_VALUE
    # 000108  PUSH_EXC_INFO
    # 000110  LOAD_GLOBAL 0 (ValueError)
    # 000120  CHECK_EXC_MATCH
    # 000122  POP_JUMP_IF_FALSE 6 (to 138)
    # 000126  NOT_TAKEN
    # 000128  POP_TOP
    # 000130  LOAD_CONST 1 (None)
    # 000132  STORE_FAST 3 (value)
    # 000134  POP_EXCEPT
    # 000136  JUMP_BACKWARD_NO_INTERRUPT 59 (to 20)
    # 000138  RERAISE 0
    # 000140  COPY 3
    # 000142  POP_EXCEPT
    # 000144  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 82 08 36 00 b6 0d 41 06 03 c1 05 01 41 06 03
def loop_arms_after_try(items, flag, effect):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 62; 136 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 42 (to 94)
    # 000010  STORE_FAST 3 (item)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 2 (effect)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (item)
    # 000020  CALL 1
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 3 (item)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 21 (to 86)
    # 000044  NOT_TAKEN
    # 000046  LOAD_FAST_BORROW 1 (flag)
    # 000048  TO_BOOL
    # 000056  POP_JUMP_IF_FALSE 3 (to 66)
    # 000060  NOT_TAKEN
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  LOAD_FAST_BORROW 2 (effect)
    # 000068  PUSH_NULL
    # 000070  LOAD_SMALL_INT 2
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  JUMP_BACKWARD 40 (to 6)
    # 000086  LOAD_FAST_BORROW 3 (item)
    # 000088  SWAP 2
    # 000090  POP_TOP
    # 000092  RETURN_VALUE
    # 000094  END_FOR
    # 000096  POP_ITER
    # 000098  LOAD_SMALL_INT 4
    # 000100  RETURN_VALUE
    # 000102  PUSH_EXC_INFO
    # 000104  LOAD_GLOBAL 0 (ValueError)
    # 000114  CHECK_EXC_MATCH
    # 000116  POP_JUMP_IF_FALSE 4 (to 128)
    # 000120  NOT_TAKEN
    # 000122  POP_TOP
    # 000124  POP_EXCEPT
    # 000126  JUMP_BACKWARD_NO_INTERRUPT 49 (to 30)
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 87 08 33 02 b3 0b 41 01 05 c1 00 01 41 01 05
def values_after_try(first, second, effect):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 77; 200 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 2 (effect)
    # 000006  PUSH_NULL
    # 000008  LOAD_SMALL_INT 0
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST_BORROW 0 (first)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 3 (to 40)
    # 000034  NOT_TAKEN
    # 000036  LOAD_SMALL_INT 1
    # 000038  JUMP_FORWARD 1 (to 42)
    # 000040  LOAD_SMALL_INT 2
    # 000042  STORE_FAST 3 (chosen)
    # 000044  LOAD_FAST 0 (first)
    # 000046  COPY 1
    # 000048  TO_BOOL
    # 000056  POP_JUMP_IF_FALSE 11 (to 82)
    # 000060  NOT_TAKEN
    # 000062  POP_TOP
    # 000064  LOAD_FAST 1 (second)
    # 000066  COPY 1
    # 000068  TO_BOOL
    # 000076  POP_JUMP_IF_TRUE 3 (to 86)
    # 000080  NOT_TAKEN
    # 000082  POP_TOP
    # 000084  LOAD_FAST 2 (effect)
    # 000086  STORE_FAST 4 (other)
    # 000088  LOAD_SMALL_INT 1
    # 000090  LOAD_FAST 0 (first)
    # 000092  SWAP 2
    # 000094  COPY 2
    # 000096  COMPARE_OP 18 (bool(<))
    # 000100  POP_JUMP_IF_FALSE 8 (to 120)
    # 000104  NOT_TAKEN
    # 000106  LOAD_SMALL_INT 3
    # 000108  COMPARE_OP 18 (bool(<))
    # 000112  POP_JUMP_IF_FALSE 15 (to 146)
    # 000116  NOT_TAKEN
    # 000118  JUMP_FORWARD 3 (to 126)
    # 000120  POP_TOP
    # 000122  LOAD_FAST_BORROW 4 (other)
    # 000124  RETURN_VALUE
    # 000126  LOAD_FAST_BORROW 1 (second)
    # 000128  TO_BOOL
    # 000136  POP_JUMP_IF_FALSE 3 (to 146)
    # 000140  NOT_TAKEN
    # 000142  LOAD_FAST_BORROW 3 (chosen)
    # 000144  RETURN_VALUE
    # 000146  LOAD_FAST_BORROW 4 (other)
    # 000148  RETURN_VALUE
    # 000150  PUSH_EXC_INFO
    # 000152  LOAD_GLOBAL 0 (ValueError)
    # 000162  CHECK_EXC_MATCH
    # 000164  POP_JUMP_IF_FALSE 12 (to 192)
    # 000168  NOT_TAKEN
    # 000170  POP_TOP
    # 000172  LOAD_FAST 2 (effect)
    # 000174  PUSH_NULL
    # 000176  LOAD_SMALL_INT 1
    # 000178  CALL 1
    # 000186  POP_TOP
    # 000188  POP_EXCEPT
    # 000190  JUMP_BACKWARD_NO_INTERRUPT 86 (to 20)
    # 000192  RERAISE 0
    # 000194  COPY 3
    # 000196  POP_EXCEPT
    # 000198  RERAISE 1
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: 82 08 41 0b 00 c1 0b 13 41 21 03 c1 20 01 41 21
    # exception bytes +16: 03
def return_in_protected_loop(items, effect, other):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 89; 118 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 23 (to 58)
    # 000012  STORE_FAST 3 (item)
    # 000014  LOAD_FAST_BORROW 3 (item)
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_FALSE 5 (to 38)
    # 000028  NOT_TAKEN
    # 000030  LOAD_FAST_BORROW 3 (item)
    # 000032  SWAP 2
    # 000034  POP_TOP
    # 000036  RETURN_VALUE
    # 000038  LOAD_FAST_BORROW 1 (effect)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST_BORROW 3 (item)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  JUMP_BACKWARD 25 (to 8)
    # 000058  END_FOR
    # 000060  POP_ITER
    # 000062  LOAD_SMALL_INT 9
    # 000064  RETURN_VALUE
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_GLOBAL 0 (ValueError)
    # 000078  CHECK_EXC_MATCH
    # 000080  POP_JUMP_IF_FALSE 13 (to 110)
    # 000084  NOT_TAKEN
    # 000086  POP_TOP
    # 000088  LOAD_FAST 2 (other)
    # 000090  PUSH_NULL
    # 000092  LOAD_SMALL_INT 1
    # 000094  CALL 1
    # 000102  POP_TOP
    # 000104  POP_EXCEPT
    # 000106  LOAD_SMALL_INT 9
    # 000108  RETURN_VALUE
    # 000110  RERAISE 0
    # 000112  COPY 3
    # 000114  POP_EXCEPT
    # 000116  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 10 21 00 93 0c 21 00 a1 13 38 03 b7 01 38 03
def else_test_after_try(text, effect):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 100; 166 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (text)
    # 000006  LOAD_ATTR 1 (encode + NULL|self)
    # 000026  LOAD_CONST 0 (ascii)
    # 000028  CALL 1
    # 000036  STORE_FAST 0 (text)
    # 000038  LOAD_SMALL_INT 0
    # 000040  LOAD_GLOBAL 3 (len + NULL)
    # 000050  LOAD_FAST_BORROW 0 (text)
    # 000052  CALL 1
    # 000060  SWAP 2
    # 000062  COPY 2
    # 000064  COMPARE_OP 18 (bool(<))
    # 000068  POP_JUMP_IF_FALSE 10 (to 92)
    # 000072  NOT_TAKEN
    # 000074  LOAD_SMALL_INT 64
    # 000076  COMPARE_OP 18 (bool(<))
    # 000080  POP_JUMP_IF_FALSE 5 (to 94)
    # 000084  NOT_TAKEN
    # 000086  NOP
    # 000088  LOAD_FAST_BORROW 0 (text)
    # 000090  RETURN_VALUE
    # 000092  POP_TOP
    # 000094  LOAD_GLOBAL 5 (ValueError + NULL)
    # 000104  LOAD_CONST 1 (label)
    # 000106  CALL 1
    # 000114  RAISE_VARARGS 1
    # 000116  PUSH_EXC_INFO
    # 000118  LOAD_GLOBAL 4 (ValueError)
    # 000128  CHECK_EXC_MATCH
    # 000130  POP_JUMP_IF_FALSE 4 (to 142)
    # 000134  NOT_TAKEN
    # 000136  POP_TOP
    # 000138  POP_EXCEPT
    # 000140  JUMP_FORWARD 4 (to 150)
    # 000142  RERAISE 0
    # 000144  COPY 3
    # 000146  POP_EXCEPT
    # 000148  RERAISE 1
    # 000150  LOAD_FAST 1 (effect)
    # 000152  PUSH_NULL
    # 000154  LOAD_FAST 0 (text)
    # 000156  CALL 1
    # 000164  RETURN_VALUE
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 82 11 3a 00 ba 0b 41 08 03 c1 07 01 41 08 03
def chain_then_protected(first, second, effect):
    token = effect(first)
    while token == '!':
        token = effect(second)
    if token == '(':
        token = effect(1)
        if token != ')':
            raise ValueError('unbalanced')
        pass
        return token
    if token == 'n':
        token = effect(2)
        return token
    try:
        value = int(token, 10)
    except ValueError:
        raise KeyError(token) from None
    token = effect(value)
    return token
def read_until_blocked(sock, sink):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 131; 142 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST_BORROW 0 (sock)
    # 000008  LOAD_ATTR 1 (recv + NULL|self)
    # 000028  LOAD_CONST 1 (4096)
    # 000030  CALL 1
    # 000038  STORE_FAST 2 (data)
    # 000040  LOAD_FAST_BORROW 2 (data)
    # 000042  TO_BOOL
    # 000050  POP_JUMP_IF_TRUE 3 (to 60)
    # 000054  NOT_TAKEN
    # 000056  LOAD_CONST 2 (None)
    # 000058  RETURN_VALUE
    # 000060  LOAD_FAST_BORROW 1 (sink)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 2 (data)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_BACKWARD 39 (to 2)
    # 000080  PUSH_EXC_INFO
    # 000082  LOAD_GLOBAL 2 (InterruptedError)
    # 000092  CHECK_EXC_MATCH
    # 000094  POP_JUMP_IF_FALSE 5 (to 108)
    # 000098  NOT_TAKEN
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  JUMP_BACKWARD 53 (to 2)
    # 000108  LOAD_GLOBAL 4 (BlockingIOError)
    # 000118  CHECK_EXC_MATCH
    # 000120  POP_JUMP_IF_FALSE 5 (to 134)
    # 000124  NOT_TAKEN
    # 000126  POP_TOP
    # 000128  POP_EXCEPT
    # 000130  LOAD_CONST 2 (None)
    # 000132  RETURN_VALUE
    # 000134  RERAISE 0
    # 000136  COPY 3
    # 000138  POP_EXCEPT
    # 000140  RERAISE 1
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 83 18 28 00 9e 08 28 00 a8 0b 41 04 03 b6 08 41
    # exception bytes +16: 04 03 bf 01 41 04 03 c1 03 01 41 04 03
def copy_blocks(source, sink, size):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.14, first line 144; 292 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (memoryview + NULL)
    # 000012  LOAD_GLOBAL 3 (bytearray + NULL)
    # 000022  LOAD_FAST_BORROW 2 (size)
    # 000024  CALL 1
    # 000032  CALL 1
    # 000040  COPY 1
    # 000042  LOAD_SPECIAL 1 (__exit__)
    # 000044  SWAP 2
    # 000046  SWAP 3
    # 000048  LOAD_SPECIAL 0 (__enter__)
    # 000050  CALL 0
    # 000058  STORE_FAST 3 (view)
    # 000060  NOP
    # 000062  LOAD_FAST_BORROW 0 (source)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST_BORROW 3 (view)
    # 000068  CALL 1
    # 000076  STORE_FAST 4 (count)
    # 000078  LOAD_FAST_BORROW 4 (count)
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_TRUE 2 (to 96)
    # 000092  NOT_TAKEN
    # 000094  JUMP_FORWARD 48 (to 192)
    # 000096  LOAD_FAST_BORROW_LOAD_FAST_BORROW 66 (count, size)
    # 000098  COMPARE_OP 18 (bool(<))
    # 000102  POP_JUMP_IF_FALSE 33 (to 172)
    # 000106  NOT_TAKEN
    # 000108  LOAD_FAST_BORROW 3 (view)
    # 000110  LOAD_CONST 1 (None)
    # 000112  LOAD_FAST_BORROW 4 (count)
    # 000114  BINARY_SLICE
    # 000116  COPY 1
    # 000118  LOAD_SPECIAL 1 (__exit__)
    # 000120  SWAP 2
    # 000122  SWAP 3
    # 000124  LOAD_SPECIAL 0 (__enter__)
    # 000126  CALL 0
    # 000134  STORE_FAST 5 (part)
    # 000136  LOAD_FAST_BORROW 1 (sink)
    # 000138  PUSH_NULL
    # 000140  LOAD_FAST_BORROW 5 (part)
    # 000142  CALL 1
    # 000150  POP_TOP
    # 000152  LOAD_CONST 1 (None)
    # 000154  LOAD_CONST 1 (None)
    # 000156  LOAD_CONST 1 (None)
    # 000158  CALL 3
    # 000166  POP_TOP
    # 000168  JUMP_BACKWARD 56 (to 60)
    # 000172  LOAD_FAST_BORROW 1 (sink)
    # 000174  PUSH_NULL
    # 000176  LOAD_FAST_BORROW 3 (view)
    # 000178  CALL 1
    # 000186  POP_TOP
    # 000188  JUMP_BACKWARD 66 (to 60)
    # 000192  LOAD_CONST 1 (None)
    # 000194  LOAD_CONST 1 (None)
    # 000196  LOAD_CONST 1 (None)
    # 000198  CALL 3
    # 000206  POP_TOP
    # 000208  LOAD_CONST 1 (None)
    # 000210  RETURN_VALUE
    # 000212  PUSH_EXC_INFO
    # 000214  WITH_EXCEPT_START
    # 000216  TO_BOOL
    # 000224  POP_JUMP_IF_TRUE 2 (to 232)
    # 000228  NOT_TAKEN
    # 000230  RERAISE 2
    # 000232  POP_TOP
    # 000234  POP_EXCEPT
    # 000236  POP_TOP
    # 000238  POP_TOP
    # 000240  POP_TOP
    # 000242  JUMP_BACKWARD 93 (to 60)
    # 000246  COPY 3
    # 000248  POP_EXCEPT
    # 000250  RERAISE 1
    # 000252  PUSH_EXC_INFO
    # 000254  WITH_EXCEPT_START
    # 000256  TO_BOOL
    # 000264  POP_JUMP_IF_TRUE 2 (to 272)
    # 000268  NOT_TAKEN
    # 000270  RERAISE 2
    # 000272  POP_TOP
    # 000274  POP_EXCEPT
    # 000276  POP_TOP
    # 000278  POP_TOP
    # 000280  POP_TOP
    # 000282  LOAD_CONST 1 (None)
    # 000284  RETURN_VALUE
    # 000286  COPY 3
    # 000288  POP_EXCEPT
    # 000290  RERAISE 1
    # exception table: 40 encoded bytes (validated)
    # exception bytes +0: 9d 11 41 3e 05 af 14 41 3e 05 c1 03 09 41 2a 09
    # exception bytes +16: c1 0c 14 41 3e 05 c1 2a 0b 41 3b 0d c1 35 09 41
    # exception bytes +32: 3e 05 c1 3e 0b 42 0f 09
def run_queue(lock, queue, clock, delay, blocking):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.14, first line 157; 326 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (lock)
    # 000006  COPY 1
    # 000008  LOAD_SPECIAL 1 (__exit__)
    # 000010  SWAP 2
    # 000012  SWAP 3
    # 000014  LOAD_SPECIAL 0 (__enter__)
    # 000016  CALL 0
    # 000024  POP_TOP
    # 000026  LOAD_FAST_BORROW 1 (queue)
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_TRUE 12 (to 64)
    # 000040  NOT_TAKEN
    # 000042  NOP
    # 000044  LOAD_CONST 1 (None)
    # 000046  LOAD_CONST 1 (None)
    # 000048  LOAD_CONST 1 (None)
    # 000050  CALL 3
    # 000058  POP_TOP
    # 000060  LOAD_CONST 1 (None)
    # 000062  RETURN_VALUE
    # 000064  LOAD_FAST_BORROW 1 (queue)
    # 000066  LOAD_SMALL_INT 0
    # 000068  BINARY_OP 26 ([])
    # 000080  UNPACK_SEQUENCE 2
    # 000084  STORE_FAST_STORE_FAST 86 (when, action)
    # 000086  LOAD_FAST_BORROW 2 (clock)
    # 000088  PUSH_NULL
    # 000090  CALL 0
    # 000098  STORE_FAST 7 (now)
    # 000100  LOAD_FAST_BORROW_LOAD_FAST_BORROW 87 (when, now)
    # 000102  COMPARE_OP 148 (bool(>))
    # 000106  POP_JUMP_IF_FALSE 4 (to 118)
    # 000110  NOT_TAKEN
    # 000112  LOAD_CONST 0 (True)
    # 000114  STORE_FAST 8 (wait)
    # 000116  JUMP_FORWARD 18 (to 154)
    # 000118  LOAD_CONST 2 (False)
    # 000120  STORE_FAST 8 (wait)
    # 000122  LOAD_FAST_BORROW 1 (queue)
    # 000124  LOAD_ATTR 1 (pop + NULL|self)
    # 000144  CALL 0
    # 000152  POP_TOP
    # 000154  LOAD_CONST 1 (None)
    # 000156  LOAD_CONST 1 (None)
    # 000158  LOAD_CONST 1 (None)
    # 000160  CALL 3
    # 000168  POP_TOP
    # 000170  LOAD_FAST_CHECK 8 (wait)
    # 000172  TO_BOOL
    # 000180  POP_JUMP_IF_FALSE 35 (to 254)
    # 000184  NOT_TAKEN
    # 000186  LOAD_FAST_BORROW 4 (blocking)
    # 000188  TO_BOOL
    # 000196  POP_JUMP_IF_TRUE 10 (to 220)
    # 000200  NOT_TAKEN
    # 000202  LOAD_FAST_CHECK 5 (when)
    # 000204  LOAD_FAST_CHECK 7 (now)
    # 000206  BINARY_OP 10 (-)
    # 000218  RETURN_VALUE
    # 000220  LOAD_FAST_BORROW 3 (delay)
    # 000222  PUSH_NULL
    # 000224  LOAD_FAST_CHECK 5 (when)
    # 000226  LOAD_FAST_CHECK 7 (now)
    # 000228  BINARY_OP 10 (-)
    # 000240  CALL 1
    # 000248  POP_TOP
    # 000250  JUMP_BACKWARD 126 (to 2)
    # 000254  LOAD_FAST_CHECK 6 (action)
    # 000256  PUSH_NULL
    # 000258  CALL 0
    # 000266  POP_TOP
    # 000268  LOAD_FAST_BORROW 3 (delay)
    # 000270  PUSH_NULL
    # 000272  LOAD_SMALL_INT 0
    # 000274  CALL 1
    # 000282  POP_TOP
    # 000284  JUMP_BACKWARD 143 (to 2)
    # 000288  PUSH_EXC_INFO
    # 000290  WITH_EXCEPT_START
    # 000292  TO_BOOL
    # 000300  POP_JUMP_IF_TRUE 2 (to 308)
    # 000304  NOT_TAKEN
    # 000306  RERAISE 2
    # 000308  POP_TOP
    # 000310  POP_EXCEPT
    # 000312  POP_TOP
    # 000314  POP_TOP
    # 000316  POP_TOP
    # 000318  JUMP_BACKWARD_NO_INTERRUPT 75 (to 170)
    # 000320  COPY 3
    # 000322  POP_EXCEPT
    # 000324  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 8c 0a 42 10 05 a0 2d 42 10 05 c2 10 0b 42 20 09
def module_details(name, error, find, package):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 178; 720 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (name)
    # 000004  LOAD_ATTR 1 (startswith + NULL|self)
    # 000024  LOAD_CONST 0 (.)
    # 000026  CALL 1
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_FALSE 9 (to 64)
    # 000046  NOT_TAKEN
    # 000048  LOAD_FAST_BORROW 1 (error)
    # 000050  PUSH_NULL
    # 000052  LOAD_CONST 1 (relative)
    # 000054  CALL 1
    # 000062  RAISE_VARARGS 1
    # 000064  LOAD_FAST_BORROW 0 (name)
    # 000066  LOAD_ATTR 3 (rpartition + NULL|self)
    # 000086  LOAD_CONST 0 (.)
    # 000088  CALL 1
    # 000096  UNPACK_SEQUENCE 3
    # 000100  STORE_FAST 4 (pkg)
    # 000102  POP_TOP
    # 000104  STORE_FAST 5 (_)
    # 000106  LOAD_FAST_BORROW 4 (pkg)
    # 000108  TO_BOOL
    # 000116  POP_JUMP_IF_FALSE 60 (to 240)
    # 000120  NOT_TAKEN
    # 000122  NOP
    # 000124  LOAD_GLOBAL 5 (__import__ + NULL)
    # 000134  LOAD_FAST_BORROW 4 (pkg)
    # 000136  CALL 1
    # 000144  POP_TOP
    # 000146  LOAD_FAST_BORROW 3 (package)
    # 000148  LOAD_ATTR 11 (get + NULL|self)
    # 000168  LOAD_FAST_BORROW 0 (name)
    # 000170  CALL 1
    # 000178  STORE_FAST 7 (existing)
    # 000180  LOAD_FAST_BORROW 7 (existing)
    # 000182  POP_JUMP_IF_NONE 27 (to 240)
    # 000186  NOT_TAKEN
    # 000188  LOAD_GLOBAL 13 (hasattr + NULL)
    # 000198  LOAD_FAST_BORROW 7 (existing)
    # 000200  LOAD_CONST 3 (__path__)
    # 000202  CALL 2
    # 000210  TO_BOOL
    # 000218  POP_JUMP_IF_TRUE 9 (to 240)
    # 000222  NOT_TAKEN
    # 000224  LOAD_FAST_BORROW 2 (find)
    # 000226  PUSH_NULL
    # 000228  LOAD_FAST_BORROW 7 (existing)
    # 000230  CALL 1
    # 000238  POP_TOP
    # 000240  NOP
    # 000242  LOAD_FAST_BORROW 2 (find)
    # 000244  PUSH_NULL
    # 000246  LOAD_FAST_BORROW 0 (name)
    # 000248  CALL 1
    # 000256  STORE_FAST 8 (spec)
    # 000258  LOAD_FAST 8 (spec)
    # 000260  POP_JUMP_IF_NOT_NONE 16 (to 296)
    # 000264  NOT_TAKEN
    # 000266  LOAD_FAST 1 (error)
    # 000268  PUSH_NULL
    # 000270  LOAD_CONST 7 (No module named %s)
    # 000272  LOAD_FAST 0 (name)
    # 000274  BINARY_OP 6 (%)
    # 000286  CALL 1
    # 000294  RAISE_VARARGS 1
    # 000296  LOAD_FAST 8 (spec)
    # 000298  RETURN_VALUE
    # 000300  PUSH_EXC_INFO
    # 000302  LOAD_GLOBAL 6 (ImportError)
    # 000312  CHECK_EXC_MATCH
    # 000314  POP_JUMP_IF_FALSE 83 (to 484)
    # 000318  NOT_TAKEN
    # 000320  STORE_FAST 6 (e)
    # 000322  LOAD_FAST 6 (e)
    # 000324  LOAD_ATTR 8 (name)
    # 000344  POP_JUMP_IF_NONE 58 (to 464)
    # 000348  NOT_TAKEN
    # 000350  LOAD_FAST 6 (e)
    # 000352  LOAD_ATTR 8 (name)
    # 000372  LOAD_FAST 4 (pkg)
    # 000374  COMPARE_OP 119 (bool(!=))
    # 000378  POP_JUMP_IF_FALSE 42 (to 466)
    # 000382  NOT_TAKEN
    # 000384  LOAD_FAST 4 (pkg)
    # 000386  LOAD_ATTR 1 (startswith + NULL|self)
    # 000406  LOAD_FAST 6 (e)
    # 000408  LOAD_ATTR 8 (name)
    # 000428  LOAD_CONST 0 (.)
    # 000430  BINARY_OP 0 (+)
    # 000442  CALL 1
    # 000450  TO_BOOL
    # 000458  POP_JUMP_IF_TRUE 2 (to 466)
    # 000462  NOT_TAKEN
    # 000464  RAISE_VARARGS 0
    # 000466  POP_EXCEPT
    # 000468  LOAD_CONST 2 (None)
    # 000470  STORE_FAST 6 (e)
    # 000472  DELETE_FAST 6 (e)
    # 000474  JUMP_BACKWARD_NO_INTERRUPT 165 (to 146)
    # 000476  LOAD_CONST 2 (None)
    # 000478  STORE_FAST 6 (e)
    # 000480  DELETE_FAST 6 (e)
    # 000482  RERAISE 1
    # 000484  RERAISE 0
    # 000486  COPY 3
    # 000488  POP_EXCEPT
    # 000490  RERAISE 1
    # 000492  PUSH_EXC_INFO
    # 000494  LOAD_GLOBAL 6 (ImportError)
    # 000504  LOAD_GLOBAL 14 (AttributeError)
    # 000514  LOAD_GLOBAL 16 (TypeError)
    # 000524  LOAD_GLOBAL 18 (ValueError)
    # 000534  BUILD_TUPLE 4
    # 000536  CHECK_EXC_MATCH
    # 000538  POP_JUMP_IF_FALSE 85 (to 712)
    # 000542  NOT_TAKEN
    # 000544  STORE_FAST 9 (ex)
    # 000546  LOAD_CONST 4 (Error while finding module specification for {!r} ({}: {}))
    # 000548  STORE_FAST 10 (msg)
    # 000550  LOAD_FAST 0 (name)
    # 000552  LOAD_ATTR 21 (endswith + NULL|self)
    # 000572  LOAD_CONST 5 (.py)
    # 000574  CALL 1
    # 000582  TO_BOOL
    # 000590  POP_JUMP_IF_FALSE 10 (to 614)
    # 000594  NOT_TAKEN
    # 000596  LOAD_FAST 10 (msg)
    # 000598  LOAD_CONST 6 ( again)
    # 000600  BINARY_OP 13 (+=)
    # 000612  STORE_FAST 10 (msg)
    # 000614  LOAD_FAST 1 (error)
    # 000616  PUSH_NULL
    # 000618  LOAD_FAST 10 (msg)
    # 000620  LOAD_ATTR 23 (format + NULL|self)
    # 000640  LOAD_FAST 0 (name)
    # 000642  LOAD_GLOBAL 25 (type + NULL)
    # 000652  LOAD_FAST 9 (ex)
    # 000654  CALL 1
    # 000662  LOAD_ATTR 26 (__name__)
    # 000682  LOAD_FAST 9 (ex)
    # 000684  CALL 3
    # 000692  CALL 1
    # 000700  LOAD_FAST 9 (ex)
    # 000702  RAISE_VARARGS 2
    # 000704  LOAD_CONST 2 (None)
    # 000706  STORE_FAST 9 (ex)
    # 000708  DELETE_FAST 9 (ex)
    # 000710  RERAISE 1
    # 000712  RERAISE 0
    # 000714  COPY 3
    # 000716  POP_EXCEPT
    # 000718  RERAISE 1
    # exception table: 55 encoded bytes (validated)
    # exception bytes +0: be 0b 42 16 00 c1 39 08 43 36 00 c2 16 0b 43 33
    # exception bytes +16: 03 c2 21 41 06 43 2e 03 c3 28 01 43 2e 03 c3 2e
    # exception bytes +32: 05 43 33 03 c3 36 1b 45 25 03 c4 11 41 0f 45 20
    # exception bytes +48: 03 c5 20 05 45 25 03
