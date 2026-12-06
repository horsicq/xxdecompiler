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
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 5 before slot 4; continuation allocation order is unproven
    ...
    # CPython 3.13, first line 27; 160 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 2 (effect)
    # 000006  PUSH_NULL
    # 000008  LOAD_CONST 1 (0)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (first)
    # 000022  TO_BOOL
    # 000030  POP_JUMP_IF_FALSE 16 (to 66)
    # 000034  LOAD_FAST 1 (second)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_TRUE 9 (to 66)
    # 000048  LOAD_FAST 2 (effect)
    # 000050  PUSH_NULL
    # 000052  LOAD_CONST 3 (2)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  RETURN_CONST 5 (4)
    # 000066  LOAD_FAST 0 (first)
    # 000068  TO_BOOL
    # 000076  POP_JUMP_IF_TRUE 15 (to 110)
    # 000080  LOAD_FAST 1 (second)
    # 000082  TO_BOOL
    # 000090  POP_JUMP_IF_TRUE 8 (to 110)
    # 000094  LOAD_FAST 2 (effect)
    # 000096  PUSH_NULL
    # 000098  LOAD_CONST 4 (3)
    # 000100  CALL 1
    # 000108  POP_TOP
    # 000110  RETURN_CONST 5 (4)
    # 000112  PUSH_EXC_INFO
    # 000114  LOAD_GLOBAL 0 (ValueError)
    # 000124  CHECK_EXC_MATCH
    # 000126  POP_JUMP_IF_FALSE 11 (to 152)
    # 000130  POP_TOP
    # 000132  LOAD_FAST 2 (effect)
    # 000134  PUSH_NULL
    # 000136  LOAD_CONST 2 (1)
    # 000138  CALL 1
    # 000146  POP_TOP
    # 000148  POP_EXCEPT
    # 000150  JUMP_BACKWARD_NO_INTERRUPT 66 (to 20)
    # 000152  RERAISE 0
    # 000154  COPY 3
    # 000156  POP_EXCEPT
    # 000158  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 82 08 38 00 b8 12 41 0d 03 c1 0c 01 41 0d 03
def assertion_after_try(first, second, effect):
    try:
        effect(0)
    except ValueError:
        effect(1)
    assert first and (second or effect), 'm'
    return 4
def guarded_value_tests(first, second, effect):
    try:
        value = effect(0)
    except ValueError:
        value = None
    if value is None or (not first or not second):
        return 1
    if first:
        if second:
            return 2
        return 3
    return 4
def loop_arms_after_try(items, flag, effect):
    for item in items:
        try:
            effect(item)
        except ValueError:
            pass
        if item:
            if flag:
                continue
            effect(2)
            continue
        return item
    return 4
def values_after_try(first, second, effect):
    try:
        effect(0)
    except ValueError:
        effect(1)
    chosen = 1 if first else 2
    other = first and second or effect
    if 1 < first < 3:
        if second:
            return chosen
    return other
def return_in_protected_loop(items, effect, other):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 89; 110 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 22 (to 56)
    # 000012  STORE_FAST 3 (item)
    # 000014  LOAD_FAST 3 (item)
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_FALSE 4 (to 36)
    # 000028  LOAD_FAST 3 (item)
    # 000030  SWAP 2
    # 000032  POP_TOP
    # 000034  RETURN_VALUE
    # 000036  LOAD_FAST 1 (effect)
    # 000038  PUSH_NULL
    # 000040  LOAD_FAST 3 (item)
    # 000042  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 24 (to 8)
    # 000056  END_FOR
    # 000058  POP_TOP
    # 000060  RETURN_CONST 2 (9)
    # 000062  PUSH_EXC_INFO
    # 000064  LOAD_GLOBAL 0 (ValueError)
    # 000074  CHECK_EXC_MATCH
    # 000076  POP_JUMP_IF_FALSE 11 (to 102)
    # 000080  POP_TOP
    # 000082  LOAD_FAST 2 (other)
    # 000084  PUSH_NULL
    # 000086  LOAD_CONST 1 (1)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  RETURN_CONST 2 (9)
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0f 1f 00 92 0c 1f 00 9f 12 34 03 b3 01 34 03
def else_test_after_try(text, effect):
    try:
        text = text.encode('ascii')
    except ValueError:
        pass
    else:
        if 0 < len(text) < 64:
            return text
        raise ValueError('label')
    return effect(text)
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
    else:
        token = effect(value)
        return token
def read_until_blocked(sock, sink):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.13, first line 131; 132 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (sock)
    # 000008  LOAD_ATTR 1 (recv + NULL|self)
    # 000028  LOAD_CONST 1 (4096)
    # 000030  CALL 1
    # 000038  STORE_FAST 2 (data)
    # 000040  LOAD_FAST 2 (data)
    # 000042  TO_BOOL
    # 000050  POP_JUMP_IF_TRUE 1 (to 56)
    # 000054  RETURN_CONST 0 (None)
    # 000056  LOAD_FAST 1 (sink)
    # 000058  PUSH_NULL
    # 000060  LOAD_FAST 2 (data)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 36 (to 4)
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 2 (InterruptedError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 4 (to 102)
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  JUMP_BACKWARD 50 (to 2)
    # 000102  LOAD_GLOBAL 4 (BlockingIOError)
    # 000112  CHECK_EXC_MATCH
    # 000114  POP_JUMP_IF_FALSE 3 (to 124)
    # 000118  POP_TOP
    # 000120  POP_EXCEPT
    # 000122  RETURN_CONST 0 (None)
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 83 18 26 00 9c 08 26 00 a6 0a 3f 03 b3 09 3f 03
    # exception bytes +16: be 01 3f 03
def copy_blocks(source, sink, size):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.13, first line 144; 240 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (memoryview + NULL)
    # 000012  LOAD_GLOBAL 3 (bytearray + NULL)
    # 000022  LOAD_FAST 2 (size)
    # 000024  CALL 1
    # 000032  CALL 1
    # 000040  BEFORE_WITH
    # 000042  STORE_FAST 3 (view)
    # 000044  NOP
    # 000046  LOAD_FAST 0 (source)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (view)
    # 000052  CALL 1
    # 000060  STORE_FAST 4 (count)
    # 000062  LOAD_FAST 4 (count)
    # 000064  TO_BOOL
    # 000072  POP_JUMP_IF_TRUE 1 (to 78)
    # 000076  JUMP_FORWARD 38 (to 154)
    # 000078  LOAD_FAST_LOAD_FAST 66 (count, size)
    # 000080  COMPARE_OP 18 (bool(<))
    # 000084  POP_JUMP_IF_FALSE 23 (to 134)
    # 000088  LOAD_FAST 3 (view)
    # 000090  LOAD_CONST 0 (None)
    # 000092  LOAD_FAST 4 (count)
    # 000094  BINARY_SLICE
    # 000096  BEFORE_WITH
    # 000098  STORE_FAST 5 (part)
    # 000100  LOAD_FAST 1 (sink)
    # 000102  PUSH_NULL
    # 000104  LOAD_FAST 5 (part)
    # 000106  CALL 1
    # 000114  POP_TOP
    # 000116  LOAD_CONST 0 (None)
    # 000118  LOAD_CONST 0 (None)
    # 000120  LOAD_CONST 0 (None)
    # 000122  CALL 2
    # 000130  POP_TOP
    # 000132  JUMP_FORWARD 8 (to 150)
    # 000134  LOAD_FAST 1 (sink)
    # 000136  PUSH_NULL
    # 000138  LOAD_FAST 3 (view)
    # 000140  CALL 1
    # 000148  POP_TOP
    # 000150  JUMP_BACKWARD 54 (to 46)
    # 000154  LOAD_CONST 0 (None)
    # 000156  LOAD_CONST 0 (None)
    # 000158  LOAD_CONST 0 (None)
    # 000160  CALL 2
    # 000168  POP_TOP
    # 000170  RETURN_CONST 0 (None)
    # 000172  PUSH_EXC_INFO
    # 000174  WITH_EXCEPT_START
    # 000176  TO_BOOL
    # 000184  POP_JUMP_IF_TRUE 1 (to 190)
    # 000188  RERAISE 2
    # 000190  POP_TOP
    # 000192  POP_EXCEPT
    # 000194  POP_TOP
    # 000196  POP_TOP
    # 000198  JUMP_BACKWARD_NO_INTERRUPT 25 (to 150)
    # 000200  COPY 3
    # 000202  POP_EXCEPT
    # 000204  RERAISE 1
    # 000206  PUSH_EXC_INFO
    # 000208  WITH_EXCEPT_START
    # 000210  TO_BOOL
    # 000218  POP_JUMP_IF_TRUE 1 (to 224)
    # 000222  RERAISE 2
    # 000224  POP_TOP
    # 000226  POP_EXCEPT
    # 000228  POP_TOP
    # 000230  POP_TOP
    # 000232  RETURN_CONST 0 (None)
    # 000234  COPY 3
    # 000236  POP_EXCEPT
    # 000238  RERAISE 1
    # exception table: 33 encoded bytes (validated)
    # exception bytes +0: 95 1c 41 27 03 b1 09 41 16 05 ba 13 41 27 03 c1
    # exception bytes +16: 16 0a 41 24 09 c1 20 07 41 27 03 c1 27 0a 41 35
    # exception bytes +32: 07
def run_queue(lock, queue, clock, delay, blocking):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.13, first line 157; 270 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (lock)
    # 000006  BEFORE_WITH
    # 000008  POP_TOP
    # 000010  LOAD_FAST 1 (queue)
    # 000012  TO_BOOL
    # 000020  POP_JUMP_IF_TRUE 10 (to 44)
    # 000024  NOP
    # 000026  LOAD_CONST 0 (None)
    # 000028  LOAD_CONST 0 (None)
    # 000030  LOAD_CONST 0 (None)
    # 000032  CALL 2
    # 000040  POP_TOP
    # 000042  RETURN_CONST 0 (None)
    # 000044  LOAD_FAST 1 (queue)
    # 000046  LOAD_CONST 2 (0)
    # 000048  BINARY_SUBSCR
    # 000052  UNPACK_SEQUENCE 2
    # 000056  STORE_FAST_STORE_FAST 86 (when, action)
    # 000058  LOAD_FAST 2 (clock)
    # 000060  PUSH_NULL
    # 000062  CALL 0
    # 000070  STORE_FAST 7 (now)
    # 000072  LOAD_FAST_LOAD_FAST 87 (when, now)
    # 000074  COMPARE_OP 148 (bool(>))
    # 000078  POP_JUMP_IF_FALSE 3 (to 88)
    # 000082  LOAD_CONST 1 (True)
    # 000084  STORE_FAST 8 (wait)
    # 000086  JUMP_FORWARD 18 (to 124)
    # 000088  LOAD_CONST 3 (False)
    # 000090  STORE_FAST 8 (wait)
    # 000092  LOAD_FAST 1 (queue)
    # 000094  LOAD_ATTR 1 (pop + NULL|self)
    # 000114  CALL 0
    # 000122  POP_TOP
    # 000124  LOAD_CONST 0 (None)
    # 000126  LOAD_CONST 0 (None)
    # 000128  LOAD_CONST 0 (None)
    # 000130  CALL 2
    # 000138  POP_TOP
    # 000140  LOAD_FAST_CHECK 8 (wait)
    # 000142  TO_BOOL
    # 000150  POP_JUMP_IF_FALSE 24 (to 202)
    # 000154  LOAD_FAST 4 (blocking)
    # 000156  TO_BOOL
    # 000164  POP_JUMP_IF_TRUE 5 (to 178)
    # 000168  LOAD_FAST_CHECK 5 (when)
    # 000170  LOAD_FAST_CHECK 7 (now)
    # 000172  BINARY_OP 10 (-)
    # 000176  RETURN_VALUE
    # 000178  LOAD_FAST 3 (delay)
    # 000180  PUSH_NULL
    # 000182  LOAD_FAST_CHECK 5 (when)
    # 000184  LOAD_FAST_CHECK 7 (now)
    # 000186  BINARY_OP 10 (-)
    # 000190  CALL 1
    # 000198  POP_TOP
    # 000200  JUMP_FORWARD 15 (to 232)
    # 000202  LOAD_FAST_CHECK 6 (action)
    # 000204  PUSH_NULL
    # 000206  CALL 0
    # 000214  POP_TOP
    # 000216  LOAD_FAST 3 (delay)
    # 000218  PUSH_NULL
    # 000220  LOAD_CONST 2 (0)
    # 000222  CALL 1
    # 000230  POP_TOP
    # 000232  JUMP_BACKWARD 116 (to 4)
    # 000236  PUSH_EXC_INFO
    # 000238  WITH_EXCEPT_START
    # 000240  TO_BOOL
    # 000248  POP_JUMP_IF_TRUE 1 (to 254)
    # 000252  RERAISE 2
    # 000254  POP_TOP
    # 000256  POP_EXCEPT
    # 000258  POP_TOP
    # 000260  POP_TOP
    # 000262  JUMP_BACKWARD_NO_INTERRUPT 62 (to 140)
    # 000264  COPY 3
    # 000266  POP_EXCEPT
    # 000268  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 84 09 41 36 03 96 28 41 36 03 c1 36 0a 42 04 07
def module_details(name, error, find, package):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 178; 674 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (name)
    # 000004  LOAD_ATTR 1 (startswith + NULL|self)
    # 000024  LOAD_CONST 1 (.)
    # 000026  CALL 1
    # 000034  TO_BOOL
    # 000042  POP_JUMP_IF_FALSE 8 (to 62)
    # 000046  LOAD_FAST 1 (error)
    # 000048  PUSH_NULL
    # 000050  LOAD_CONST 2 (relative)
    # 000052  CALL 1
    # 000060  RAISE_VARARGS 1
    # 000062  LOAD_FAST 0 (name)
    # 000064  LOAD_ATTR 3 (rpartition + NULL|self)
    # 000084  LOAD_CONST 1 (.)
    # 000086  CALL 1
    # 000094  UNPACK_SEQUENCE 3
    # 000098  STORE_FAST 4 (pkg)
    # 000100  POP_TOP
    # 000102  STORE_FAST 5 (_)
    # 000104  LOAD_FAST 4 (pkg)
    # 000106  TO_BOOL
    # 000114  POP_JUMP_IF_FALSE 57 (to 232)
    # 000118  NOP
    # 000120  LOAD_GLOBAL 5 (__import__ + NULL)
    # 000130  LOAD_FAST 4 (pkg)
    # 000132  CALL 1
    # 000140  POP_TOP
    # 000142  LOAD_FAST 3 (package)
    # 000144  LOAD_ATTR 11 (get + NULL|self)
    # 000164  LOAD_FAST 0 (name)
    # 000166  CALL 1
    # 000174  STORE_FAST 7 (existing)
    # 000176  LOAD_FAST 7 (existing)
    # 000178  POP_JUMP_IF_NONE 25 (to 232)
    # 000182  LOAD_GLOBAL 13 (hasattr + NULL)
    # 000192  LOAD_FAST 7 (existing)
    # 000194  LOAD_CONST 3 (__path__)
    # 000196  CALL 2
    # 000204  TO_BOOL
    # 000212  POP_JUMP_IF_TRUE 8 (to 232)
    # 000216  LOAD_FAST 2 (find)
    # 000218  PUSH_NULL
    # 000220  LOAD_FAST 7 (existing)
    # 000222  CALL 1
    # 000230  POP_TOP
    # 000232  NOP
    # 000234  LOAD_FAST 2 (find)
    # 000236  PUSH_NULL
    # 000238  LOAD_FAST 0 (name)
    # 000240  CALL 1
    # 000248  STORE_FAST 8 (spec)
    # 000250  LOAD_FAST 8 (spec)
    # 000252  POP_JUMP_IF_NOT_NONE 11 (to 278)
    # 000256  LOAD_FAST 1 (error)
    # 000258  PUSH_NULL
    # 000260  LOAD_CONST 7 (No module named %s)
    # 000262  LOAD_FAST 0 (name)
    # 000264  BINARY_OP 6 (%)
    # 000268  CALL 1
    # 000276  RAISE_VARARGS 1
    # 000278  LOAD_FAST 8 (spec)
    # 000280  RETURN_VALUE
    # 000282  PUSH_EXC_INFO
    # 000284  LOAD_GLOBAL 6 (ImportError)
    # 000294  CHECK_EXC_MATCH
    # 000296  POP_JUMP_IF_FALSE 75 (to 450)
    # 000300  STORE_FAST 6 (e)
    # 000302  LOAD_FAST 6 (e)
    # 000304  LOAD_ATTR 8 (name)
    # 000324  POP_JUMP_IF_NONE 51 (to 430)
    # 000328  LOAD_FAST 6 (e)
    # 000330  LOAD_ATTR 8 (name)
    # 000350  LOAD_FAST 4 (pkg)
    # 000352  COMPARE_OP 119 (bool(!=))
    # 000356  POP_JUMP_IF_FALSE 36 (to 432)
    # 000360  LOAD_FAST 4 (pkg)
    # 000362  LOAD_ATTR 1 (startswith + NULL|self)
    # 000382  LOAD_FAST 6 (e)
    # 000384  LOAD_ATTR 8 (name)
    # 000404  LOAD_CONST 1 (.)
    # 000406  BINARY_OP 0 (+)
    # 000410  CALL 1
    # 000418  TO_BOOL
    # 000426  POP_JUMP_IF_TRUE 1 (to 432)
    # 000430  RAISE_VARARGS 0
    # 000432  POP_EXCEPT
    # 000434  LOAD_CONST 0 (None)
    # 000436  STORE_FAST 6 (e)
    # 000438  DELETE_FAST 6 (e)
    # 000440  JUMP_BACKWARD_NO_INTERRUPT 150 (to 142)
    # 000442  LOAD_CONST 0 (None)
    # 000444  STORE_FAST 6 (e)
    # 000446  DELETE_FAST 6 (e)
    # 000448  RERAISE 1
    # 000450  RERAISE 0
    # 000452  COPY 3
    # 000454  POP_EXCEPT
    # 000456  RERAISE 1
    # 000458  PUSH_EXC_INFO
    # 000460  LOAD_GLOBAL 6 (ImportError)
    # 000470  LOAD_GLOBAL 14 (AttributeError)
    # 000480  LOAD_GLOBAL 16 (TypeError)
    # 000490  LOAD_GLOBAL 18 (ValueError)
    # 000500  BUILD_TUPLE 4
    # 000502  CHECK_EXC_MATCH
    # 000504  POP_JUMP_IF_FALSE 79 (to 666)
    # 000508  STORE_FAST 9 (ex)
    # 000510  LOAD_CONST 4 (Error while finding module specification for {!r} ({}: {}))
    # 000512  STORE_FAST 10 (msg)
    # 000514  LOAD_FAST 0 (name)
    # 000516  LOAD_ATTR 21 (endswith + NULL|self)
    # 000536  LOAD_CONST 5 (.py)
    # 000538  CALL 1
    # 000546  TO_BOOL
    # 000554  POP_JUMP_IF_FALSE 5 (to 568)
    # 000558  LOAD_FAST 10 (msg)
    # 000560  LOAD_CONST 6 ( again)
    # 000562  BINARY_OP 13 (+=)
    # 000566  STORE_FAST 10 (msg)
    # 000568  LOAD_FAST 1 (error)
    # 000570  PUSH_NULL
    # 000572  LOAD_FAST 10 (msg)
    # 000574  LOAD_ATTR 23 (format + NULL|self)
    # 000594  LOAD_FAST 0 (name)
    # 000596  LOAD_GLOBAL 25 (type + NULL)
    # 000606  LOAD_FAST 9 (ex)
    # 000608  CALL 1
    # 000616  LOAD_ATTR 26 (__name__)
    # 000636  LOAD_FAST 9 (ex)
    # 000638  CALL 3
    # 000646  CALL 1
    # 000654  LOAD_FAST 9 (ex)
    # 000656  RAISE_VARARGS 2
    # 000658  LOAD_CONST 0 (None)
    # 000660  STORE_FAST 9 (ex)
    # 000662  DELETE_FAST 9 (ex)
    # 000664  RERAISE 1
    # 000666  RERAISE 0
    # 000668  COPY 3
    # 000670  POP_EXCEPT
    # 000672  RERAISE 1
    # exception table: 49 encoded bytes (validated)
    # exception bytes +0: bc 0b 42 0d 00 c1 35 08 43 25 00 c2 0d 0a 43 22
    # exception bytes +16: 03 c2 17 41 01 43 1d 03 c3 1d 05 43 22 03 c3 25
    # exception bytes +32: 1a 45 0e 03 c3 3f 41 0a 45 09 03 c5 09 05 45 0e
    # exception bytes +48: 03
