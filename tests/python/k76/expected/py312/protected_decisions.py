# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Plain decisions, joins and loop exits in code that also owns a try statement.\x0a\x0aPreservation controls. Several of these bodies stay refused: the plain decision\x0areducers remain closed for code with exception entries (see docs/PYTHON_K76.md).\x0aThe per-release snapshots pin which bodies are recovered; every recovered body\x0amust compare equal. Compile-only fixture: nothing here is executed by the tests.\x0a'
def arm_before_protected_arm(first, second, effect):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 12; 142 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (first)
    # 000004  POP_JUMP_IF_FALSE 16 (to 38)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 2 (effect)
    # 000010  LOAD_CONST 1 (1)
    # 000012  CALL 1
    # 000020  POP_TOP
    # 000022  LOAD_FAST 1 (second)
    # 000024  POP_JUMP_IF_FALSE 26 (to 78)
    # 000026  LOAD_GLOBAL 0 (ValueError)
    # 000036  RAISE_VARARGS 1
    # 000038  LOAD_FAST 1 (second)
    # 000040  POP_JUMP_IF_FALSE 9 (to 60)
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 2 (effect)
    # 000046  LOAD_CONST 2 (2)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_FORWARD 9 (to 78)
    # 000060  NOP
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 2 (effect)
    # 000066  LOAD_CONST 3 (3)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  PUSH_NULL
    # 000080  LOAD_FAST 2 (effect)
    # 000082  LOAD_CONST 5 (4)
    # 000084  CALL 1
    # 000092  POP_TOP
    # 000094  RETURN_CONST 0 (None)
    # 000096  PUSH_EXC_INFO
    # 000098  LOAD_GLOBAL 0 (ValueError)
    # 000108  CHECK_EXC_MATCH
    # 000110  POP_JUMP_IF_FALSE 11 (to 134)
    # 000112  POP_TOP
    # 000114  PUSH_NULL
    # 000116  LOAD_FAST 2 (effect)
    # 000118  LOAD_CONST 4 (5)
    # 000120  CALL 1
    # 000128  POP_TOP
    # 000130  POP_EXCEPT
    # 000132  JUMP_BACKWARD 28 (to 78)
    # 000134  RERAISE 0
    # 000136  COPY 3
    # 000138  POP_EXCEPT
    # 000140  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 9f 08 30 00 b0 11 41 04 03 c1 03 01 41 04 03
def decision_after_try(first, second, effect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 5 before slot 4; continuation allocation order is unproven
    ...
    # CPython 3.12, first line 27; 118 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 2 (effect)
    # 000008  LOAD_CONST 1 (0)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (first)
    # 000022  POP_JUMP_IF_FALSE 11 (to 46)
    # 000024  LOAD_FAST 1 (second)
    # 000026  POP_JUMP_IF_TRUE 9 (to 46)
    # 000028  PUSH_NULL
    # 000030  LOAD_FAST 2 (effect)
    # 000032  LOAD_CONST 3 (2)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  RETURN_CONST 5 (4)
    # 000046  LOAD_FAST 0 (first)
    # 000048  POP_JUMP_IF_TRUE 10 (to 70)
    # 000050  LOAD_FAST 1 (second)
    # 000052  POP_JUMP_IF_TRUE 8 (to 70)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 2 (effect)
    # 000058  LOAD_CONST 4 (3)
    # 000060  CALL 1
    # 000068  POP_TOP
    # 000070  RETURN_CONST 5 (4)
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_GLOBAL 0 (ValueError)
    # 000084  CHECK_EXC_MATCH
    # 000086  POP_JUMP_IF_FALSE 11 (to 110)
    # 000088  POP_TOP
    # 000090  PUSH_NULL
    # 000092  LOAD_FAST 2 (effect)
    # 000094  LOAD_CONST 2 (1)
    # 000096  CALL 1
    # 000104  POP_TOP
    # 000106  POP_EXCEPT
    # 000108  JUMP_BACKWARD 45 (to 20)
    # 000110  RERAISE 0
    # 000112  COPY 3
    # 000114  POP_EXCEPT
    # 000116  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 08 24 00 a4 11 38 03 b7 01 38 03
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
    # CPython 3.12, first line 89; 96 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 16 (to 44)
    # 000012  STORE_FAST 3 (item)
    # 000014  LOAD_FAST 3 (item)
    # 000016  POP_JUMP_IF_FALSE 4 (to 26)
    # 000018  LOAD_FAST 3 (item)
    # 000020  SWAP 2
    # 000022  POP_TOP
    # 000024  RETURN_VALUE
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 1 (effect)
    # 000030  LOAD_FAST 3 (item)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 18 (to 8)
    # 000044  END_FOR
    # 000046  NOP
    # 000048  RETURN_CONST 2 (9)
    # 000050  PUSH_EXC_INFO
    # 000052  LOAD_GLOBAL 0 (ValueError)
    # 000062  CHECK_EXC_MATCH
    # 000064  POP_JUMP_IF_FALSE 11 (to 88)
    # 000066  POP_TOP
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST 2 (other)
    # 000072  LOAD_CONST 1 (1)
    # 000074  CALL 1
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  RETURN_CONST 2 (9)
    # 000088  RERAISE 0
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0a 19 00 8d 0a 19 00 99 11 2d 03 ac 01 2d 03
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
    # CPython 3.12, first line 131; 114 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (sock)
    # 000008  LOAD_ATTR 1 (NULL|self + recv)
    # 000028  LOAD_CONST 1 (4096)
    # 000030  CALL 1
    # 000038  STORE_FAST 2 (data)
    # 000040  LOAD_FAST 2 (data)
    # 000042  POP_JUMP_IF_TRUE 1 (to 46)
    # 000044  RETURN_CONST 0 (None)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 1 (sink)
    # 000050  LOAD_FAST 2 (data)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 30 (to 4)
    # 000064  PUSH_EXC_INFO
    # 000066  LOAD_GLOBAL 2 (InterruptedError)
    # 000076  CHECK_EXC_MATCH
    # 000078  POP_JUMP_IF_FALSE 3 (to 86)
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  JUMP_BACKWARD 42 (to 2)
    # 000086  LOAD_GLOBAL 4 (BlockingIOError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 3 (to 106)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  RETURN_CONST 0 (None)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 83 13 20 00 97 08 20 00 a0 09 36 03 ab 08 36 03
    # exception bytes +16: b5 01 36 03
def copy_blocks(source, sink, size):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.12, first line 144; 210 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + memoryview)
    # 000012  LOAD_GLOBAL 3 (NULL + bytearray)
    # 000022  LOAD_FAST 2 (size)
    # 000024  CALL 1
    # 000032  CALL 1
    # 000040  BEFORE_WITH
    # 000042  STORE_FAST 3 (view)
    # 000044  NOP
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST 0 (source)
    # 000050  LOAD_FAST 3 (view)
    # 000052  CALL 1
    # 000060  STORE_FAST 4 (count)
    # 000062  LOAD_FAST 4 (count)
    # 000064  POP_JUMP_IF_TRUE 1 (to 68)
    # 000066  JUMP_FORWARD 37 (to 142)
    # 000068  LOAD_FAST 4 (count)
    # 000070  LOAD_FAST 2 (size)
    # 000072  COMPARE_OP 2 (<)
    # 000076  POP_JUMP_IF_FALSE 23 (to 124)
    # 000078  LOAD_FAST 3 (view)
    # 000080  LOAD_CONST 0 (None)
    # 000082  LOAD_FAST 4 (count)
    # 000084  BINARY_SLICE
    # 000086  BEFORE_WITH
    # 000088  STORE_FAST 5 (part)
    # 000090  PUSH_NULL
    # 000092  LOAD_FAST 1 (sink)
    # 000094  LOAD_FAST 5 (part)
    # 000096  CALL 1
    # 000104  POP_TOP
    # 000106  LOAD_CONST 0 (None)
    # 000108  LOAD_CONST 0 (None)
    # 000110  LOAD_CONST 0 (None)
    # 000112  CALL 2
    # 000120  POP_TOP
    # 000122  JUMP_FORWARD 8 (to 140)
    # 000124  PUSH_NULL
    # 000126  LOAD_FAST 1 (sink)
    # 000128  LOAD_FAST 3 (view)
    # 000130  CALL 1
    # 000138  POP_TOP
    # 000140  JUMP_BACKWARD 48 (to 46)
    # 000142  NOP
    # 000144  LOAD_CONST 0 (None)
    # 000146  LOAD_CONST 0 (None)
    # 000148  LOAD_CONST 0 (None)
    # 000150  CALL 2
    # 000158  POP_TOP
    # 000160  RETURN_CONST 0 (None)
    # 000162  PUSH_EXC_INFO
    # 000164  WITH_EXCEPT_START
    # 000166  POP_JUMP_IF_TRUE 1 (to 170)
    # 000168  RERAISE 2
    # 000170  POP_TOP
    # 000172  POP_EXCEPT
    # 000174  POP_TOP
    # 000176  POP_TOP
    # 000178  JUMP_BACKWARD 20 (to 140)
    # 000180  COPY 3
    # 000182  POP_EXCEPT
    # 000184  RERAISE 1
    # 000186  PUSH_EXC_INFO
    # 000188  WITH_EXCEPT_START
    # 000190  POP_JUMP_IF_TRUE 1 (to 194)
    # 000192  RERAISE 2
    # 000194  POP_TOP
    # 000196  POP_EXCEPT
    # 000198  POP_TOP
    # 000200  POP_TOP
    # 000202  RETURN_CONST 0 (None)
    # 000204  COPY 3
    # 000206  POP_EXCEPT
    # 000208  RERAISE 1
    # exception table: 33 encoded bytes (validated)
    # exception bytes +0: 95 17 41 1d 03 ac 09 41 11 05 b5 12 41 1d 03 c1
    # exception bytes +16: 11 05 41 1a 09 c1 16 07 41 1d 03 c1 1d 05 41 26
    # exception bytes +32: 07
def run_queue(lock, queue, clock, delay, blocking):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.12, first line 157; 230 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (lock)
    # 000006  BEFORE_WITH
    # 000008  POP_TOP
    # 000010  LOAD_FAST 1 (queue)
    # 000012  POP_JUMP_IF_TRUE 10 (to 34)
    # 000014  NOP
    # 000016  LOAD_CONST 0 (None)
    # 000018  LOAD_CONST 0 (None)
    # 000020  LOAD_CONST 0 (None)
    # 000022  CALL 2
    # 000030  POP_TOP
    # 000032  RETURN_CONST 0 (None)
    # 000034  LOAD_FAST 1 (queue)
    # 000036  LOAD_CONST 2 (0)
    # 000038  BINARY_SUBSCR
    # 000042  UNPACK_SEQUENCE 2
    # 000046  STORE_FAST 5 (when)
    # 000048  STORE_FAST 6 (action)
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST 2 (clock)
    # 000054  CALL 0
    # 000062  STORE_FAST 7 (now)
    # 000064  LOAD_FAST 5 (when)
    # 000066  LOAD_FAST 7 (now)
    # 000068  COMPARE_OP 68 (>)
    # 000072  POP_JUMP_IF_FALSE 3 (to 80)
    # 000074  LOAD_CONST 1 (True)
    # 000076  STORE_FAST 8 (wait)
    # 000078  JUMP_FORWARD 18 (to 116)
    # 000080  LOAD_CONST 3 (False)
    # 000082  STORE_FAST 8 (wait)
    # 000084  LOAD_FAST 1 (queue)
    # 000086  LOAD_ATTR 1 (NULL|self + pop)
    # 000106  CALL 0
    # 000114  POP_TOP
    # 000116  LOAD_CONST 0 (None)
    # 000118  LOAD_CONST 0 (None)
    # 000120  LOAD_CONST 0 (None)
    # 000122  CALL 2
    # 000130  POP_TOP
    # 000132  LOAD_FAST_CHECK 8 (wait)
    # 000134  POP_JUMP_IF_FALSE 19 (to 174)
    # 000136  LOAD_FAST 4 (blocking)
    # 000138  POP_JUMP_IF_TRUE 5 (to 150)
    # 000140  LOAD_FAST_CHECK 5 (when)
    # 000142  LOAD_FAST_CHECK 7 (now)
    # 000144  BINARY_OP 10 (-)
    # 000148  RETURN_VALUE
    # 000150  PUSH_NULL
    # 000152  LOAD_FAST 3 (delay)
    # 000154  LOAD_FAST_CHECK 5 (when)
    # 000156  LOAD_FAST_CHECK 7 (now)
    # 000158  BINARY_OP 10 (-)
    # 000162  CALL 1
    # 000170  POP_TOP
    # 000172  JUMP_FORWARD 15 (to 204)
    # 000174  PUSH_NULL
    # 000176  LOAD_FAST_CHECK 6 (action)
    # 000178  CALL 0
    # 000186  POP_TOP
    # 000188  PUSH_NULL
    # 000190  LOAD_FAST 3 (delay)
    # 000192  LOAD_CONST 2 (0)
    # 000194  CALL 1
    # 000202  POP_TOP
    # 000204  JUMP_BACKWARD 101 (to 4)
    # 000206  PUSH_EXC_INFO
    # 000208  WITH_EXCEPT_START
    # 000210  POP_JUMP_IF_TRUE 1 (to 214)
    # 000212  RERAISE 2
    # 000214  POP_TOP
    # 000216  POP_EXCEPT
    # 000218  POP_TOP
    # 000220  POP_TOP
    # 000222  JUMP_BACKWARD 46 (to 132)
    # 000224  COPY 3
    # 000226  POP_EXCEPT
    # 000228  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 84 04 41 27 03 91 29 41 27 03 c1 27 05 41 30 07
def module_details(name, error, find, package):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 178; 612 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (name)
    # 000004  LOAD_ATTR 1 (NULL|self + startswith)
    # 000024  LOAD_CONST 1 (.)
    # 000026  CALL 1
    # 000034  POP_JUMP_IF_FALSE 8 (to 52)
    # 000036  PUSH_NULL
    # 000038  LOAD_FAST 1 (error)
    # 000040  LOAD_CONST 2 (relative)
    # 000042  CALL 1
    # 000050  RAISE_VARARGS 1
    # 000052  LOAD_FAST 0 (name)
    # 000054  LOAD_ATTR 3 (NULL|self + rpartition)
    # 000074  LOAD_CONST 1 (.)
    # 000076  CALL 1
    # 000084  UNPACK_SEQUENCE 3
    # 000088  STORE_FAST 4 (pkg)
    # 000090  STORE_FAST 5 (_)
    # 000092  STORE_FAST 5 (_)
    # 000094  LOAD_FAST 4 (pkg)
    # 000096  POP_JUMP_IF_FALSE 51 (to 200)
    # 000098  NOP
    # 000100  LOAD_GLOBAL 5 (NULL + __import__)
    # 000110  LOAD_FAST 4 (pkg)
    # 000112  CALL 1
    # 000120  POP_TOP
    # 000122  LOAD_FAST 3 (package)
    # 000124  LOAD_ATTR 11 (NULL|self + get)
    # 000144  LOAD_FAST 0 (name)
    # 000146  CALL 1
    # 000154  STORE_FAST 7 (existing)
    # 000156  LOAD_FAST 7 (existing)
    # 000158  POP_JUMP_IF_NONE 20 (to 200)
    # 000160  LOAD_GLOBAL 13 (NULL + hasattr)
    # 000170  LOAD_FAST 7 (existing)
    # 000172  LOAD_CONST 3 (__path__)
    # 000174  CALL 2
    # 000182  POP_JUMP_IF_TRUE 8 (to 200)
    # 000184  PUSH_NULL
    # 000186  LOAD_FAST 2 (find)
    # 000188  LOAD_FAST 7 (existing)
    # 000190  CALL 1
    # 000198  POP_TOP
    # 000200  NOP
    # 000202  PUSH_NULL
    # 000204  LOAD_FAST 2 (find)
    # 000206  LOAD_FAST 0 (name)
    # 000208  CALL 1
    # 000216  STORE_FAST 8 (spec)
    # 000218  LOAD_FAST 8 (spec)
    # 000220  POP_JUMP_IF_NOT_NONE 11 (to 244)
    # 000222  PUSH_NULL
    # 000224  LOAD_FAST 1 (error)
    # 000226  LOAD_CONST 7 (No module named %s)
    # 000228  LOAD_FAST 0 (name)
    # 000230  BINARY_OP 6 (%)
    # 000234  CALL 1
    # 000242  RAISE_VARARGS 1
    # 000244  LOAD_FAST 8 (spec)
    # 000246  RETURN_VALUE
    # 000248  PUSH_EXC_INFO
    # 000250  LOAD_GLOBAL 6 (ImportError)
    # 000260  CHECK_EXC_MATCH
    # 000262  POP_JUMP_IF_FALSE 68 (to 400)
    # 000264  STORE_FAST 6 (e)
    # 000266  LOAD_FAST 6 (e)
    # 000268  LOAD_ATTR 8 (name)
    # 000288  POP_JUMP_IF_NONE 45 (to 380)
    # 000290  LOAD_FAST 6 (e)
    # 000292  LOAD_ATTR 8 (name)
    # 000312  LOAD_FAST 4 (pkg)
    # 000314  COMPARE_OP 55 (!=)
    # 000318  POP_JUMP_IF_FALSE 31 (to 382)
    # 000320  LOAD_FAST 4 (pkg)
    # 000322  LOAD_ATTR 1 (NULL|self + startswith)
    # 000342  LOAD_FAST 6 (e)
    # 000344  LOAD_ATTR 8 (name)
    # 000364  LOAD_CONST 1 (.)
    # 000366  BINARY_OP 0 (+)
    # 000370  CALL 1
    # 000378  POP_JUMP_IF_TRUE 1 (to 382)
    # 000380  RAISE_VARARGS 0
    # 000382  POP_EXCEPT
    # 000384  LOAD_CONST 0 (None)
    # 000386  STORE_FAST 6 (e)
    # 000388  DELETE_FAST 6 (e)
    # 000390  JUMP_BACKWARD 135 (to 122)
    # 000392  LOAD_CONST 0 (None)
    # 000394  STORE_FAST 6 (e)
    # 000396  DELETE_FAST 6 (e)
    # 000398  RERAISE 1
    # 000400  RERAISE 0
    # 000402  COPY 3
    # 000404  POP_EXCEPT
    # 000406  RERAISE 1
    # 000408  PUSH_EXC_INFO
    # 000410  LOAD_GLOBAL 6 (ImportError)
    # 000420  LOAD_GLOBAL 14 (AttributeError)
    # 000430  LOAD_GLOBAL 16 (TypeError)
    # 000440  LOAD_GLOBAL 18 (ValueError)
    # 000450  BUILD_TUPLE 4
    # 000452  CHECK_EXC_MATCH
    # 000454  POP_JUMP_IF_FALSE 74 (to 604)
    # 000456  STORE_FAST 9 (ex)
    # 000458  LOAD_CONST 4 (Error while finding module specification for {!r} ({}: {}))
    # 000460  STORE_FAST 10 (msg)
    # 000462  LOAD_FAST 0 (name)
    # 000464  LOAD_ATTR 21 (NULL|self + endswith)
    # 000484  LOAD_CONST 5 (.py)
    # 000486  CALL 1
    # 000494  POP_JUMP_IF_FALSE 5 (to 506)
    # 000496  LOAD_FAST 10 (msg)
    # 000498  LOAD_CONST 6 ( again)
    # 000500  BINARY_OP 13 (+=)
    # 000504  STORE_FAST 10 (msg)
    # 000506  PUSH_NULL
    # 000508  LOAD_FAST 1 (error)
    # 000510  LOAD_FAST 10 (msg)
    # 000512  LOAD_ATTR 23 (NULL|self + format)
    # 000532  LOAD_FAST 0 (name)
    # 000534  LOAD_GLOBAL 25 (NULL + type)
    # 000544  LOAD_FAST 9 (ex)
    # 000546  CALL 1
    # 000554  LOAD_ATTR 26 (__name__)
    # 000574  LOAD_FAST 9 (ex)
    # 000576  CALL 3
    # 000584  CALL 1
    # 000592  LOAD_FAST 9 (ex)
    # 000594  RAISE_VARARGS 2
    # 000596  LOAD_CONST 0 (None)
    # 000598  STORE_FAST 9 (ex)
    # 000600  DELETE_FAST 9 (ex)
    # 000602  RERAISE 1
    # 000604  RERAISE 0
    # 000606  COPY 3
    # 000608  POP_EXCEPT
    # 000610  RERAISE 1
    # exception table: 48 encoded bytes (validated)
    # exception bytes +0: b2 0b 41 3c 00 c1 25 08 43 0c 00 c1 3c 09 43 09
    # exception bytes +16: 03 c2 05 3a 43 04 03 c3 04 05 43 09 03 c3 0c 19
    # exception bytes +32: 44 2f 03 c3 25 41 05 44 2a 03 c4 2a 05 44 2f 03
