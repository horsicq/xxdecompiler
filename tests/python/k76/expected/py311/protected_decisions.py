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
    elif not first:
        if not second:
            effect(3)
    return 4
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
    # CPython 3.11, first line 89; 108 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 19 (to 48)
    # 000010  STORE_FAST 3 (item)
    # 000012  LOAD_FAST 3 (item)
    # 000014  POP_JUMP_FORWARD_IF_FALSE 4 (to 24)
    # 000016  LOAD_FAST 3 (item)
    # 000018  SWAP 2
    # 000020  POP_TOP
    # 000022  RETURN_VALUE
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST 1 (effect)
    # 000028  LOAD_FAST 3 (item)
    # 000030  PRECALL 1
    # 000034  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 20 (to 8)
    # 000048  JUMP_FORWARD 27 (to 104)
    # 000050  PUSH_EXC_INFO
    # 000052  LOAD_GLOBAL 0 (ValueError)
    # 000064  CHECK_EXC_MATCH
    # 000066  POP_JUMP_FORWARD_IF_FALSE 14 (to 96)
    # 000068  POP_TOP
    # 000070  PUSH_NULL
    # 000072  LOAD_FAST 2 (other)
    # 000074  LOAD_CONST 1 (1)
    # 000076  PRECALL 1
    # 000080  CALL 1
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  JUMP_FORWARD 4 (to 104)
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # 000104  LOAD_CONST 2 (9)
    # 000106  RETURN_VALUE
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 09 19 00 8c 0c 19 00 99 15 31 03 b0 01 31 03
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
    elif token == 'n':
        token = effect(2)
    else:
        try:
            value = int(token, 10)
        except ValueError:
            raise KeyError(token) from None
        token = effect(value)
    return token
def read_until_blocked(sock, sink):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.11, first line 131; 138 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (sock)
    # 000008  LOAD_METHOD 0 (recv)
    # 000030  LOAD_CONST 2 (4096)
    # 000032  PRECALL 1
    # 000036  CALL 1
    # 000046  STORE_FAST 2 (data)
    # 000048  LOAD_FAST 2 (data)
    # 000050  POP_JUMP_FORWARD_IF_TRUE 2 (to 56)
    # 000052  LOAD_CONST 0 (None)
    # 000054  RETURN_VALUE
    # 000056  PUSH_NULL
    # 000058  LOAD_FAST 1 (sink)
    # 000060  LOAD_FAST 2 (data)
    # 000062  PRECALL 1
    # 000066  CALL 1
    # 000076  POP_TOP
    # 000078  JUMP_FORWARD 28 (to 136)
    # 000080  PUSH_EXC_INFO
    # 000082  LOAD_GLOBAL 2 (InterruptedError)
    # 000094  CHECK_EXC_MATCH
    # 000096  POP_JUMP_FORWARD_IF_FALSE 3 (to 104)
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  JUMP_BACKWARD 51 (to 2)
    # 000104  LOAD_GLOBAL 4 (BlockingIOError)
    # 000116  CHECK_EXC_MATCH
    # 000118  POP_JUMP_FORWARD_IF_FALSE 4 (to 128)
    # 000120  POP_TOP
    # 000122  POP_EXCEPT
    # 000124  LOAD_CONST 0 (None)
    # 000126  RETURN_VALUE
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # 000136  JUMP_BACKWARD 67 (to 4)
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 83 17 28 00 9c 0b 28 00 a8 0a 41 01 03 b4 09 41
    # exception bytes +16: 01 03 c1 00 01 41 01 03
def copy_blocks(source, sink, size):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.11, first line 144; 272 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + memoryview)
    # 000014  LOAD_GLOBAL 3 (NULL + bytearray)
    # 000026  LOAD_FAST 2 (size)
    # 000028  PRECALL 1
    # 000032  CALL 1
    # 000042  PRECALL 1
    # 000046  CALL 1
    # 000056  BEFORE_WITH
    # 000058  STORE_FAST 3 (view)
    # 000060  NOP
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 0 (source)
    # 000066  LOAD_FAST 3 (view)
    # 000068  PRECALL 1
    # 000072  CALL 1
    # 000082  STORE_FAST 4 (count)
    # 000084  LOAD_FAST 4 (count)
    # 000086  POP_JUMP_FORWARD_IF_TRUE 1 (to 90)
    # 000088  JUMP_FORWARD 64 (to 218)
    # 000090  LOAD_FAST 4 (count)
    # 000092  LOAD_FAST 2 (size)
    # 000094  COMPARE_OP 0 (<)
    # 000100  POP_JUMP_FORWARD_IF_FALSE 46 (to 194)
    # 000102  LOAD_FAST 3 (view)
    # 000104  LOAD_CONST 0 (None)
    # 000106  LOAD_FAST 4 (count)
    # 000108  BUILD_SLICE 2
    # 000110  BINARY_SUBSCR
    # 000120  BEFORE_WITH
    # 000122  STORE_FAST 5 (part)
    # 000124  PUSH_NULL
    # 000126  LOAD_FAST 1 (sink)
    # 000128  LOAD_FAST 5 (part)
    # 000130  PRECALL 1
    # 000134  CALL 1
    # 000144  POP_TOP
    # 000146  LOAD_CONST 0 (None)
    # 000148  LOAD_CONST 0 (None)
    # 000150  LOAD_CONST 0 (None)
    # 000152  PRECALL 2
    # 000156  CALL 2
    # 000166  POP_TOP
    # 000168  JUMP_FORWARD 11 (to 192)
    # 000170  PUSH_EXC_INFO
    # 000172  WITH_EXCEPT_START
    # 000174  POP_JUMP_FORWARD_IF_TRUE 4 (to 184)
    # 000176  RERAISE 2
    # 000178  COPY 3
    # 000180  POP_EXCEPT
    # 000182  RERAISE 1
    # 000184  POP_TOP
    # 000186  POP_EXCEPT
    # 000188  POP_TOP
    # 000190  POP_TOP
    # 000192  JUMP_FORWARD 11 (to 216)
    # 000194  PUSH_NULL
    # 000196  LOAD_FAST 1 (sink)
    # 000198  LOAD_FAST 3 (view)
    # 000200  PRECALL 1
    # 000204  CALL 1
    # 000214  POP_TOP
    # 000216  JUMP_BACKWARD 78 (to 62)
    # 000218  NOP
    # 000220  LOAD_CONST 0 (None)
    # 000222  LOAD_CONST 0 (None)
    # 000224  LOAD_CONST 0 (None)
    # 000226  PRECALL 2
    # 000230  CALL 2
    # 000240  POP_TOP
    # 000242  LOAD_CONST 0 (None)
    # 000244  RETURN_VALUE
    # 000246  PUSH_EXC_INFO
    # 000248  WITH_EXCEPT_START
    # 000250  POP_JUMP_FORWARD_IF_TRUE 4 (to 260)
    # 000252  RERAISE 2
    # 000254  COPY 3
    # 000256  POP_EXCEPT
    # 000258  RERAISE 1
    # 000260  POP_TOP
    # 000262  POP_EXCEPT
    # 000264  POP_TOP
    # 000266  POP_TOP
    # 000268  LOAD_CONST 0 (None)
    # 000270  RETURN_VALUE
    # exception table: 52 encoded bytes (validated)
    # exception bytes +0: 9d 20 41 3b 03 bd 0c 41 15 05 c1 09 0c 41 3b 03
    # exception bytes +16: c1 15 04 41 19 09 c1 19 03 41 3b 03 c1 1c 01 41
    # exception bytes +32: 19 09 c1 1d 10 41 3b 03 c1 3b 04 41 3f 07 c2 02
    # exception bytes +48: 01 41 3f 07
def run_queue(lock, queue, clock, delay, blocking):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.11, first line 157; 284 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (lock)
    # 000006  BEFORE_WITH
    # 000008  POP_TOP
    # 000010  LOAD_FAST 1 (queue)
    # 000012  POP_JUMP_FORWARD_IF_TRUE 14 (to 42)
    # 000014  NOP
    # 000016  LOAD_CONST 0 (None)
    # 000018  LOAD_CONST 0 (None)
    # 000020  LOAD_CONST 0 (None)
    # 000022  PRECALL 2
    # 000026  CALL 2
    # 000036  POP_TOP
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
    # 000042  LOAD_FAST 1 (queue)
    # 000044  LOAD_CONST 2 (0)
    # 000046  BINARY_SUBSCR
    # 000056  UNPACK_SEQUENCE 2
    # 000060  STORE_FAST 5 (when)
    # 000062  STORE_FAST 6 (action)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST 2 (clock)
    # 000068  PRECALL 0
    # 000072  CALL 0
    # 000082  STORE_FAST 7 (now)
    # 000084  LOAD_FAST 5 (when)
    # 000086  LOAD_FAST 7 (now)
    # 000088  COMPARE_OP 4 (>)
    # 000094  POP_JUMP_FORWARD_IF_FALSE 3 (to 102)
    # 000096  LOAD_CONST 1 (True)
    # 000098  STORE_FAST 8 (wait)
    # 000100  JUMP_FORWARD 22 (to 146)
    # 000102  LOAD_CONST 3 (False)
    # 000104  STORE_FAST 8 (wait)
    # 000106  LOAD_FAST 1 (queue)
    # 000108  LOAD_METHOD 0 (pop)
    # 000130  PRECALL 0
    # 000134  CALL 0
    # 000144  POP_TOP
    # 000146  LOAD_CONST 0 (None)
    # 000148  LOAD_CONST 0 (None)
    # 000150  LOAD_CONST 0 (None)
    # 000152  PRECALL 2
    # 000156  CALL 2
    # 000166  POP_TOP
    # 000168  JUMP_FORWARD 11 (to 192)
    # 000170  PUSH_EXC_INFO
    # 000172  WITH_EXCEPT_START
    # 000174  POP_JUMP_FORWARD_IF_TRUE 4 (to 184)
    # 000176  RERAISE 2
    # 000178  COPY 3
    # 000180  POP_EXCEPT
    # 000182  RERAISE 1
    # 000184  POP_TOP
    # 000186  POP_EXCEPT
    # 000188  POP_TOP
    # 000190  POP_TOP
    # 000192  LOAD_FAST 8 (wait)
    # 000194  POP_JUMP_FORWARD_IF_FALSE 22 (to 240)
    # 000196  LOAD_FAST 4 (blocking)
    # 000198  POP_JUMP_FORWARD_IF_TRUE 5 (to 210)
    # 000200  LOAD_FAST 5 (when)
    # 000202  LOAD_FAST 7 (now)
    # 000204  BINARY_OP 10 (-)
    # 000208  RETURN_VALUE
    # 000210  PUSH_NULL
    # 000212  LOAD_FAST 3 (delay)
    # 000214  LOAD_FAST 5 (when)
    # 000216  LOAD_FAST 7 (now)
    # 000218  BINARY_OP 10 (-)
    # 000222  PRECALL 1
    # 000226  CALL 1
    # 000236  POP_TOP
    # 000238  JUMP_FORWARD 21 (to 282)
    # 000240  PUSH_NULL
    # 000242  LOAD_FAST 6 (action)
    # 000244  PRECALL 0
    # 000248  CALL 0
    # 000258  POP_TOP
    # 000260  PUSH_NULL
    # 000262  LOAD_FAST 3 (delay)
    # 000264  LOAD_CONST 2 (0)
    # 000266  PRECALL 1
    # 000270  CALL 1
    # 000280  POP_TOP
    # 000282  JUMP_BACKWARD 140 (to 4)
    # exception table: 22 encoded bytes (validated)
    # exception bytes +0: 84 04 41 15 03 95 34 41 15 03 c1 15 04 41 19 07
    # exception bytes +16: c1 1c 01 41 19 07
def module_details(name, error, find, package):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 178; 690 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (name)
    # 000004  LOAD_METHOD 0 (startswith)
    # 000026  LOAD_CONST 1 (.)
    # 000028  PRECALL 1
    # 000032  CALL 1
    # 000042  POP_JUMP_FORWARD_IF_FALSE 11 (to 66)
    # 000044  PUSH_NULL
    # 000046  LOAD_FAST 1 (error)
    # 000048  LOAD_CONST 2 (relative)
    # 000050  PRECALL 1
    # 000054  CALL 1
    # 000064  RAISE_VARARGS 1
    # 000066  LOAD_FAST 0 (name)
    # 000068  LOAD_METHOD 1 (rpartition)
    # 000090  LOAD_CONST 1 (.)
    # 000092  PRECALL 1
    # 000096  CALL 1
    # 000106  UNPACK_SEQUENCE 3
    # 000110  STORE_FAST 4 (pkg)
    # 000112  STORE_FAST 5 (_)
    # 000114  STORE_FAST 5 (_)
    # 000116  LOAD_FAST 4 (pkg)
    # 000118  POP_JUMP_FORWARD_IF_FALSE 138 (to 396)
    # 000120  NOP
    # 000122  LOAD_GLOBAL 5 (NULL + __import__)
    # 000134  LOAD_FAST 4 (pkg)
    # 000136  PRECALL 1
    # 000140  CALL 1
    # 000150  POP_TOP
    # 000152  JUMP_FORWARD 71 (to 296)
    # 000154  PUSH_EXC_INFO
    # 000156  LOAD_GLOBAL 6 (ImportError)
    # 000168  CHECK_EXC_MATCH
    # 000170  POP_JUMP_FORWARD_IF_FALSE 58 (to 288)
    # 000172  STORE_FAST 6 (e)
    # 000174  LOAD_FAST 6 (e)
    # 000176  LOAD_ATTR 4 (name)
    # 000186  POP_JUMP_FORWARD_IF_NONE 40 (to 268)
    # 000188  LOAD_FAST 6 (e)
    # 000190  LOAD_ATTR 4 (name)
    # 000200  LOAD_FAST 4 (pkg)
    # 000202  COMPARE_OP 3 (!=)
    # 000208  POP_JUMP_FORWARD_IF_FALSE 30 (to 270)
    # 000210  LOAD_FAST 4 (pkg)
    # 000212  LOAD_METHOD 0 (startswith)
    # 000234  LOAD_FAST 6 (e)
    # 000236  LOAD_ATTR 4 (name)
    # 000246  LOAD_CONST 1 (.)
    # 000248  BINARY_OP 0 (+)
    # 000252  PRECALL 1
    # 000256  CALL 1
    # 000266  POP_JUMP_FORWARD_IF_TRUE 1 (to 270)
    # 000268  RAISE_VARARGS 0
    # 000270  POP_EXCEPT
    # 000272  LOAD_CONST 0 (None)
    # 000274  STORE_FAST 6 (e)
    # 000276  DELETE_FAST 6 (e)
    # 000278  JUMP_FORWARD 8 (to 296)
    # 000280  LOAD_CONST 0 (None)
    # 000282  STORE_FAST 6 (e)
    # 000284  DELETE_FAST 6 (e)
    # 000286  RERAISE 1
    # 000288  RERAISE 0
    # 000290  COPY 3
    # 000292  POP_EXCEPT
    # 000294  RERAISE 1
    # 000296  LOAD_FAST 3 (package)
    # 000298  LOAD_METHOD 5 (get)
    # 000320  LOAD_FAST 0 (name)
    # 000322  PRECALL 1
    # 000326  CALL 1
    # 000336  STORE_FAST 7 (existing)
    # 000338  LOAD_FAST 7 (existing)
    # 000340  POP_JUMP_FORWARD_IF_NONE 27 (to 396)
    # 000342  LOAD_GLOBAL 13 (NULL + hasattr)
    # 000354  LOAD_FAST 7 (existing)
    # 000356  LOAD_CONST 3 (__path__)
    # 000358  PRECALL 2
    # 000362  CALL 2
    # 000372  POP_JUMP_FORWARD_IF_TRUE 11 (to 396)
    # 000374  PUSH_NULL
    # 000376  LOAD_FAST 2 (find)
    # 000378  LOAD_FAST 7 (existing)
    # 000380  PRECALL 1
    # 000384  CALL 1
    # 000394  POP_TOP
    # 000396  NOP
    # 000398  PUSH_NULL
    # 000400  LOAD_FAST 2 (find)
    # 000402  LOAD_FAST 0 (name)
    # 000404  PRECALL 1
    # 000408  CALL 1
    # 000418  STORE_FAST 8 (spec)
    # 000420  JUMP_FORWARD 116 (to 654)
    # 000422  PUSH_EXC_INFO
    # 000424  LOAD_GLOBAL 6 (ImportError)
    # 000436  LOAD_GLOBAL 14 (AttributeError)
    # 000448  LOAD_GLOBAL 16 (TypeError)
    # 000460  LOAD_GLOBAL 18 (ValueError)
    # 000472  BUILD_TUPLE 4
    # 000474  CHECK_EXC_MATCH
    # 000476  POP_JUMP_FORWARD_IF_FALSE 84 (to 646)
    # 000478  STORE_FAST 9 (ex)
    # 000480  LOAD_CONST 4 (Error while finding module specification for {!r} ({}: {}))
    # 000482  STORE_FAST 10 (msg)
    # 000484  LOAD_FAST 0 (name)
    # 000486  LOAD_METHOD 10 (endswith)
    # 000508  LOAD_CONST 5 (.py)
    # 000510  PRECALL 1
    # 000514  CALL 1
    # 000524  POP_JUMP_FORWARD_IF_FALSE 5 (to 536)
    # 000526  LOAD_FAST 10 (msg)
    # 000528  LOAD_CONST 6 ( again)
    # 000530  BINARY_OP 13 (+=)
    # 000534  STORE_FAST 10 (msg)
    # 000536  PUSH_NULL
    # 000538  LOAD_FAST 1 (error)
    # 000540  LOAD_FAST 10 (msg)
    # 000542  LOAD_METHOD 11 (format)
    # 000564  LOAD_FAST 0 (name)
    # 000566  LOAD_GLOBAL 25 (NULL + type)
    # 000578  LOAD_FAST 9 (ex)
    # 000580  PRECALL 1
    # 000584  CALL 1
    # 000594  LOAD_ATTR 13 (__name__)
    # 000604  LOAD_FAST 9 (ex)
    # 000606  PRECALL 3
    # 000610  CALL 3
    # 000620  PRECALL 1
    # 000624  CALL 1
    # 000634  LOAD_FAST 9 (ex)
    # 000636  RAISE_VARARGS 2
    # 000638  LOAD_CONST 0 (None)
    # 000640  STORE_FAST 9 (ex)
    # 000642  DELETE_FAST 9 (ex)
    # 000644  RERAISE 1
    # 000646  RERAISE 0
    # 000648  COPY 3
    # 000650  POP_EXCEPT
    # 000652  RERAISE 1
    # 000654  LOAD_FAST 8 (spec)
    # 000656  POP_JUMP_FORWARD_IF_NOT_NONE 14 (to 686)
    # 000658  PUSH_NULL
    # 000660  LOAD_FAST 1 (error)
    # 000662  LOAD_CONST 7 (No module named %s)
    # 000664  LOAD_FAST 0 (name)
    # 000666  BINARY_OP 6 (%)
    # 000670  PRECALL 1
    # 000674  CALL 1
    # 000684  RAISE_VARARGS 1
    # 000686  LOAD_FAST 8 (spec)
    # 000688  RETURN_VALUE
    # exception table: 48 encoded bytes (validated)
    # exception bytes +0: bd 0f 41 0d 00 c1 0d 0a 42 11 03 c1 17 30 42 0c
    # exception bytes +16: 03 c2 0c 05 42 11 03 c3 07 0b 43 13 00 c3 13 1d
    # exception bytes +32: 45 04 03 c3 30 41 0f 44 3f 03 c4 3f 05 45 04 03
