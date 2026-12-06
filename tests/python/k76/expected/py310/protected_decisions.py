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
    return None
def decision_after_try(first, second, effect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 5 before slot 4; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 27; 80 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  LOAD_FAST 2 (effect)
    # 000004  LOAD_CONST 1 (0)
    # 000006  CALL_FUNCTION 1
    # 000008  POP_TOP
    # 000010  POP_BLOCK
    # 000012  JUMP_FORWARD 13 (to 40)
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 0 (ValueError)
    # 000018  JUMP_IF_NOT_EXC_MATCH 19 (to 38)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 2 (effect)
    # 000028  LOAD_CONST 2 (1)
    # 000030  CALL_FUNCTION 1
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  JUMP_FORWARD 1 (to 40)
    # 000038  RERAISE 0
    # 000040  LOAD_FAST 0 (first)
    # 000042  POP_JUMP_IF_FALSE 30 (to 60)
    # 000044  LOAD_FAST 1 (second)
    # 000046  POP_JUMP_IF_TRUE 30 (to 60)
    # 000048  LOAD_FAST 2 (effect)
    # 000050  LOAD_CONST 3 (2)
    # 000052  CALL_FUNCTION 1
    # 000054  POP_TOP
    # 000056  LOAD_CONST 5 (4)
    # 000058  RETURN_VALUE
    # 000060  LOAD_FAST 0 (first)
    # 000062  POP_JUMP_IF_TRUE 38 (to 76)
    # 000064  LOAD_FAST 1 (second)
    # 000066  POP_JUMP_IF_TRUE 38 (to 76)
    # 000068  LOAD_FAST 2 (effect)
    # 000070  LOAD_CONST 4 (3)
    # 000072  CALL_FUNCTION 1
    # 000074  POP_TOP
    # 000076  LOAD_CONST 5 (4)
    # 000078  RETURN_VALUE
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
    # FALLBACK code object 5; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 62; 72 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 31 (to 68)
    # 000006  STORE_FAST 3 (item)
    # 000008  SETUP_FINALLY 6 (to 22)
    # 000010  LOAD_FAST 2 (effect)
    # 000012  LOAD_FAST 3 (item)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  JUMP_FORWARD 9 (to 40)
    # 000022  DUP_TOP
    # 000024  LOAD_GLOBAL 0 (ValueError)
    # 000026  JUMP_IF_NOT_EXC_MATCH 19 (to 38)
    # 000028  POP_TOP
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  JUMP_FORWARD 1 (to 40)
    # 000038  RERAISE 0
    # 000040  LOAD_FAST 3 (item)
    # 000042  POP_JUMP_IF_FALSE 30 (to 60)
    # 000044  LOAD_FAST 1 (flag)
    # 000046  POP_JUMP_IF_FALSE 25 (to 50)
    # 000048  JUMP_ABSOLUTE 2 (to 4)
    # 000050  LOAD_FAST 2 (effect)
    # 000052  LOAD_CONST 1 (2)
    # 000054  CALL_FUNCTION 1
    # 000056  POP_TOP
    # 000058  JUMP_ABSOLUTE 2 (to 4)
    # 000060  LOAD_FAST 3 (item)
    # 000062  ROT_TWO
    # 000064  POP_TOP
    # 000066  RETURN_VALUE
    # 000068  LOAD_CONST 2 (4)
    # 000070  RETURN_VALUE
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
    # CPython 3.10, first line 89; 68 code bytes
    # 000000  SETUP_FINALLY 19 (to 40)
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 13 (to 34)
    # 000008  STORE_FAST 3 (item)
    # 000010  LOAD_FAST 3 (item)
    # 000012  POP_JUMP_IF_FALSE 12 (to 24)
    # 000014  LOAD_FAST 3 (item)
    # 000016  ROT_TWO
    # 000018  POP_TOP
    # 000020  POP_BLOCK
    # 000022  RETURN_VALUE
    # 000024  LOAD_FAST 1 (effect)
    # 000026  LOAD_FAST 3 (item)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_TOP
    # 000032  JUMP_ABSOLUTE 3 (to 6)
    # 000034  POP_BLOCK
    # 000036  LOAD_CONST 2 (9)
    # 000038  RETURN_VALUE
    # 000040  DUP_TOP
    # 000042  LOAD_GLOBAL 0 (ValueError)
    # 000044  JUMP_IF_NOT_EXC_MATCH 33 (to 66)
    # 000046  POP_TOP
    # 000048  POP_TOP
    # 000050  POP_TOP
    # 000052  LOAD_FAST 2 (other)
    # 000054  LOAD_CONST 1 (1)
    # 000056  CALL_FUNCTION 1
    # 000058  POP_TOP
    # 000060  POP_EXCEPT
    # 000062  LOAD_CONST 2 (9)
    # 000064  RETURN_VALUE
    # 000066  RERAISE 0
def else_test_after_try(text, effect):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # effectful continuation after restoring exception state is not factored
    ...
    # CPython 3.10, first line 100; 84 code bytes
    # 000000  SETUP_FINALLY 7 (to 16)
    # 000002  LOAD_FAST 0 (text)
    # 000004  LOAD_METHOD 0 (encode)
    # 000006  LOAD_CONST 1 (ascii)
    # 000008  CALL_METHOD 1
    # 000010  STORE_FAST 0 (text)
    # 000012  POP_BLOCK
    # 000014  JUMP_FORWARD 12 (to 40)
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 1 (ValueError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 19 (to 38)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_EXCEPT
    # 000030  LOAD_FAST 1 (effect)
    # 000032  LOAD_FAST 0 (text)
    # 000034  CALL_FUNCTION 1
    # 000036  RETURN_VALUE
    # 000038  RERAISE 0
    # 000040  LOAD_CONST 2 (0)
    # 000042  LOAD_GLOBAL 2 (len)
    # 000044  LOAD_FAST 0 (text)
    # 000046  CALL_FUNCTION 1
    # 000048  DUP_TOP
    # 000050  ROT_THREE
    # 000052  COMPARE_OP 0 (<)
    # 000054  POP_JUMP_IF_FALSE 33 (to 66)
    # 000056  LOAD_CONST 3 (64)
    # 000058  COMPARE_OP 0 (<)
    # 000060  POP_JUMP_IF_FALSE 38 (to 76)
    # 000062  LOAD_FAST 0 (text)
    # 000064  RETURN_VALUE
    # 000066  POP_TOP
    # 000068  LOAD_GLOBAL 1 (ValueError)
    # 000070  LOAD_CONST 4 (label)
    # 000072  CALL_FUNCTION 1
    # 000074  RAISE_VARARGS 1
    # 000076  LOAD_GLOBAL 1 (ValueError)
    # 000078  LOAD_CONST 4 (label)
    # 000080  CALL_FUNCTION 1
    # 000082  RAISE_VARARGS 1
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
    token = effect(value)
    return token
def read_until_blocked(sock, sink):
    # FALLBACK code object 10; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.10, first line 131; 74 code bytes
    # 000000  NOP
    # 000002  SETUP_FINALLY 16 (to 36)
    # 000004  LOAD_FAST 0 (sock)
    # 000006  LOAD_METHOD 0 (recv)
    # 000008  LOAD_CONST 2 (4096)
    # 000010  CALL_METHOD 1
    # 000012  STORE_FAST 2 (data)
    # 000014  LOAD_FAST 2 (data)
    # 000016  POP_JUMP_IF_TRUE 12 (to 24)
    # 000018  POP_BLOCK
    # 000020  LOAD_CONST 0 (None)
    # 000022  RETURN_VALUE
    # 000024  LOAD_FAST 1 (sink)
    # 000026  LOAD_FAST 2 (data)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_TOP
    # 000032  POP_BLOCK
    # 000034  JUMP_FORWARD 18 (to 72)
    # 000036  DUP_TOP
    # 000038  LOAD_GLOBAL 1 (InterruptedError)
    # 000040  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  POP_TOP
    # 000048  POP_EXCEPT
    # 000050  JUMP_ABSOLUTE 0 (to 0)
    # 000052  DUP_TOP
    # 000054  LOAD_GLOBAL 2 (BlockingIOError)
    # 000056  JUMP_IF_NOT_EXC_MATCH 35 (to 70)
    # 000058  POP_TOP
    # 000060  POP_TOP
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
    # 000072  JUMP_ABSOLUTE 1 (to 2)
def copy_blocks(source, sink, size):
    # FALLBACK code object 11; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.10, first line 144; 138 code bytes
    # 000000  LOAD_GLOBAL 0 (memoryview)
    # 000002  LOAD_GLOBAL 1 (bytearray)
    # 000004  LOAD_FAST 2 (size)
    # 000006  CALL_FUNCTION 1
    # 000008  CALL_FUNCTION 1
    # 000010  SETUP_WITH 53 (to 118)
    # 000012  STORE_FAST 3 (view)
    # 000014  NOP
    # 000016  LOAD_FAST 0 (source)
    # 000018  LOAD_FAST 3 (view)
    # 000020  CALL_FUNCTION 1
    # 000022  STORE_FAST 4 (count)
    # 000024  LOAD_FAST 4 (count)
    # 000026  POP_JUMP_IF_TRUE 15 (to 30)
    # 000028  JUMP_FORWARD 36 (to 102)
    # 000030  LOAD_FAST 4 (count)
    # 000032  LOAD_FAST 2 (size)
    # 000034  COMPARE_OP 0 (<)
    # 000036  POP_JUMP_IF_FALSE 46 (to 92)
    # 000038  LOAD_FAST 3 (view)
    # 000040  LOAD_CONST 0 (None)
    # 000042  LOAD_FAST 4 (count)
    # 000044  BUILD_SLICE 2
    # 000046  BINARY_SUBSCR
    # 000048  SETUP_WITH 12 (to 74)
    # 000050  STORE_FAST 5 (part)
    # 000052  LOAD_FAST 1 (sink)
    # 000054  LOAD_FAST 5 (part)
    # 000056  CALL_FUNCTION 1
    # 000058  POP_TOP
    # 000060  POP_BLOCK
    # 000062  LOAD_CONST 0 (None)
    # 000064  DUP_TOP
    # 000066  DUP_TOP
    # 000068  CALL_FUNCTION 3
    # 000070  POP_TOP
    # 000072  JUMP_FORWARD 8 (to 90)
    # 000074  WITH_EXCEPT_START
    # 000076  POP_JUMP_IF_TRUE 40 (to 80)
    # 000078  RERAISE 1
    # 000080  POP_TOP
    # 000082  POP_TOP
    # 000084  POP_TOP
    # 000086  POP_EXCEPT
    # 000088  POP_TOP
    # 000090  JUMP_FORWARD 4 (to 100)
    # 000092  LOAD_FAST 1 (sink)
    # 000094  LOAD_FAST 3 (view)
    # 000096  CALL_FUNCTION 1
    # 000098  POP_TOP
    # 000100  JUMP_ABSOLUTE 8 (to 16)
    # 000102  POP_BLOCK
    # 000104  LOAD_CONST 0 (None)
    # 000106  DUP_TOP
    # 000108  DUP_TOP
    # 000110  CALL_FUNCTION 3
    # 000112  POP_TOP
    # 000114  LOAD_CONST 0 (None)
    # 000116  RETURN_VALUE
    # 000118  WITH_EXCEPT_START
    # 000120  POP_JUMP_IF_TRUE 62 (to 124)
    # 000122  RERAISE 1
    # 000124  POP_TOP
    # 000126  POP_TOP
    # 000128  POP_TOP
    # 000130  POP_EXCEPT
    # 000132  POP_TOP
    # 000134  LOAD_CONST 0 (None)
    # 000136  RETURN_VALUE
def run_queue(lock, queue, clock, delay, blocking):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.10, first line 157; 150 code bytes
    # 000000  NOP
    # 000002  LOAD_FAST 0 (lock)
    # 000004  SETUP_WITH 41 (to 88)
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (queue)
    # 000010  POP_JUMP_IF_TRUE 15 (to 30)
    # 000012  NOP
    # 000014  POP_BLOCK
    # 000016  LOAD_CONST 0 (None)
    # 000018  DUP_TOP
    # 000020  DUP_TOP
    # 000022  CALL_FUNCTION 3
    # 000024  POP_TOP
    # 000026  LOAD_CONST 0 (None)
    # 000028  RETURN_VALUE
    # 000030  LOAD_FAST 1 (queue)
    # 000032  LOAD_CONST 2 (0)
    # 000034  BINARY_SUBSCR
    # 000036  UNPACK_SEQUENCE 2
    # 000038  STORE_FAST 5 (when)
    # 000040  STORE_FAST 6 (action)
    # 000042  LOAD_FAST 2 (clock)
    # 000044  CALL_FUNCTION 0
    # 000046  STORE_FAST 7 (now)
    # 000048  LOAD_FAST 5 (when)
    # 000050  LOAD_FAST 7 (now)
    # 000052  COMPARE_OP 4 (>)
    # 000054  POP_JUMP_IF_FALSE 31 (to 62)
    # 000056  LOAD_CONST 1 (True)
    # 000058  STORE_FAST 8 (wait)
    # 000060  JUMP_FORWARD 6 (to 74)
    # 000062  LOAD_CONST 3 (False)
    # 000064  STORE_FAST 8 (wait)
    # 000066  LOAD_FAST 1 (queue)
    # 000068  LOAD_METHOD 0 (pop)
    # 000070  CALL_METHOD 0
    # 000072  POP_TOP
    # 000074  POP_BLOCK
    # 000076  LOAD_CONST 0 (None)
    # 000078  DUP_TOP
    # 000080  DUP_TOP
    # 000082  CALL_FUNCTION 3
    # 000084  POP_TOP
    # 000086  JUMP_FORWARD 8 (to 104)
    # 000088  WITH_EXCEPT_START
    # 000090  POP_JUMP_IF_TRUE 47 (to 94)
    # 000092  RERAISE 1
    # 000094  POP_TOP
    # 000096  POP_TOP
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  POP_TOP
    # 000104  LOAD_FAST 8 (wait)
    # 000106  POP_JUMP_IF_FALSE 67 (to 134)
    # 000108  LOAD_FAST 4 (blocking)
    # 000110  POP_JUMP_IF_TRUE 60 (to 120)
    # 000112  LOAD_FAST 5 (when)
    # 000114  LOAD_FAST 7 (now)
    # 000116  BINARY_SUBTRACT
    # 000118  RETURN_VALUE
    # 000120  LOAD_FAST 3 (delay)
    # 000122  LOAD_FAST 5 (when)
    # 000124  LOAD_FAST 7 (now)
    # 000126  BINARY_SUBTRACT
    # 000128  CALL_FUNCTION 1
    # 000130  POP_TOP
    # 000132  JUMP_FORWARD 7 (to 148)
    # 000134  LOAD_FAST 6 (action)
    # 000136  CALL_FUNCTION 0
    # 000138  POP_TOP
    # 000140  LOAD_FAST 3 (delay)
    # 000142  LOAD_CONST 2 (0)
    # 000144  CALL_FUNCTION 1
    # 000146  POP_TOP
    # 000148  JUMP_ABSOLUTE 1 (to 2)
def module_details(name, error, find, package):
    # FALLBACK code object 13; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 178; 280 code bytes
    # 000000  LOAD_FAST 0 (name)
    # 000002  LOAD_METHOD 0 (startswith)
    # 000004  LOAD_CONST 1 (.)
    # 000006  CALL_METHOD 1
    # 000008  POP_JUMP_IF_FALSE 9 (to 18)
    # 000010  LOAD_FAST 1 (error)
    # 000012  LOAD_CONST 2 (relative)
    # 000014  CALL_FUNCTION 1
    # 000016  RAISE_VARARGS 1
    # 000018  LOAD_FAST 0 (name)
    # 000020  LOAD_METHOD 1 (rpartition)
    # 000022  LOAD_CONST 1 (.)
    # 000024  CALL_METHOD 1
    # 000026  UNPACK_SEQUENCE 3
    # 000028  STORE_FAST 4 (pkg)
    # 000030  STORE_FAST 5 (_)
    # 000032  STORE_FAST 5 (_)
    # 000034  LOAD_FAST 4 (pkg)
    # 000036  POP_JUMP_IF_FALSE 81 (to 162)
    # 000038  SETUP_FINALLY 6 (to 52)
    # 000040  LOAD_GLOBAL 2 (__import__)
    # 000042  LOAD_FAST 4 (pkg)
    # 000044  CALL_FUNCTION 1
    # 000046  POP_TOP
    # 000048  POP_BLOCK
    # 000050  JUMP_FORWARD 37 (to 126)
    # 000052  DUP_TOP
    # 000054  LOAD_GLOBAL 3 (ImportError)
    # 000056  JUMP_IF_NOT_EXC_MATCH 62 (to 124)
    # 000058  POP_TOP
    # 000060  STORE_FAST 6 (e)
    # 000062  POP_TOP
    # 000064  SETUP_FINALLY 25 (to 116)
    # 000066  LOAD_FAST 6 (e)
    # 000068  LOAD_ATTR 4 (name)
    # 000070  LOAD_CONST 0 (None)
    # 000072  IS_OP 0
    # 000074  POP_JUMP_IF_TRUE 51 (to 102)
    # 000076  LOAD_FAST 6 (e)
    # 000078  LOAD_ATTR 4 (name)
    # 000080  LOAD_FAST 4 (pkg)
    # 000082  COMPARE_OP 3 (!=)
    # 000084  POP_JUMP_IF_FALSE 52 (to 104)
    # 000086  LOAD_FAST 4 (pkg)
    # 000088  LOAD_METHOD 0 (startswith)
    # 000090  LOAD_FAST 6 (e)
    # 000092  LOAD_ATTR 4 (name)
    # 000094  LOAD_CONST 1 (.)
    # 000096  BINARY_ADD
    # 000098  CALL_METHOD 1
    # 000100  POP_JUMP_IF_TRUE 52 (to 104)
    # 000102  RAISE_VARARGS 0
    # 000104  POP_BLOCK
    # 000106  POP_EXCEPT
    # 000108  LOAD_CONST 0 (None)
    # 000110  STORE_FAST 6 (e)
    # 000112  DELETE_FAST 6 (e)
    # 000114  JUMP_FORWARD 5 (to 126)
    # 000116  LOAD_CONST 0 (None)
    # 000118  STORE_FAST 6 (e)
    # 000120  DELETE_FAST 6 (e)
    # 000122  RERAISE 1
    # 000124  RERAISE 0
    # 000126  LOAD_FAST 3 (package)
    # 000128  LOAD_METHOD 5 (get)
    # 000130  LOAD_FAST 0 (name)
    # 000132  CALL_METHOD 1
    # 000134  STORE_FAST 7 (existing)
    # 000136  LOAD_FAST 7 (existing)
    # 000138  LOAD_CONST 0 (None)
    # 000140  IS_OP 1
    # 000142  POP_JUMP_IF_FALSE 81 (to 162)
    # 000144  LOAD_GLOBAL 6 (hasattr)
    # 000146  LOAD_FAST 7 (existing)
    # 000148  LOAD_CONST 3 (__path__)
    # 000150  CALL_FUNCTION 2
    # 000152  POP_JUMP_IF_TRUE 81 (to 162)
    # 000154  LOAD_FAST 2 (find)
    # 000156  LOAD_FAST 7 (existing)
    # 000158  CALL_FUNCTION 1
    # 000160  POP_TOP
    # 000162  SETUP_FINALLY 6 (to 176)
    # 000164  LOAD_FAST 2 (find)
    # 000166  LOAD_FAST 0 (name)
    # 000168  CALL_FUNCTION 1
    # 000170  STORE_FAST 8 (spec)
    # 000172  POP_BLOCK
    # 000174  JUMP_FORWARD 40 (to 256)
    # 000176  DUP_TOP
    # 000178  LOAD_GLOBAL 3 (ImportError)
    # 000180  LOAD_GLOBAL 7 (AttributeError)
    # 000182  LOAD_GLOBAL 8 (TypeError)
    # 000184  LOAD_GLOBAL 9 (ValueError)
    # 000186  BUILD_TUPLE 4
    # 000188  JUMP_IF_NOT_EXC_MATCH 127 (to 254)
    # 000190  POP_TOP
    # 000192  STORE_FAST 9 (ex)
    # 000194  POP_TOP
    # 000196  SETUP_FINALLY 24 (to 246)
    # 000198  LOAD_CONST 4 (Error while finding module specification for {!r} ({}: {}))
    # 000200  STORE_FAST 10 (msg)
    # 000202  LOAD_FAST 0 (name)
    # 000204  LOAD_METHOD 10 (endswith)
    # 000206  LOAD_CONST 5 (.py)
    # 000208  CALL_METHOD 1
    # 000210  POP_JUMP_IF_FALSE 110 (to 220)
    # 000212  LOAD_FAST 10 (msg)
    # 000214  LOAD_CONST 6 ( again)
    # 000216  INPLACE_ADD
    # 000218  STORE_FAST 10 (msg)
    # 000220  LOAD_FAST 1 (error)
    # 000222  LOAD_FAST 10 (msg)
    # 000224  LOAD_METHOD 11 (format)
    # 000226  LOAD_FAST 0 (name)
    # 000228  LOAD_GLOBAL 12 (type)
    # 000230  LOAD_FAST 9 (ex)
    # 000232  CALL_FUNCTION 1
    # 000234  LOAD_ATTR 13 (__name__)
    # 000236  LOAD_FAST 9 (ex)
    # 000238  CALL_METHOD 3
    # 000240  CALL_FUNCTION 1
    # 000242  LOAD_FAST 9 (ex)
    # 000244  RAISE_VARARGS 2
    # 000246  LOAD_CONST 0 (None)
    # 000248  STORE_FAST 9 (ex)
    # 000250  DELETE_FAST 9 (ex)
    # 000252  RERAISE 1
    # 000254  RERAISE 0
    # 000256  LOAD_FAST 8 (spec)
    # 000258  LOAD_CONST 0 (None)
    # 000260  IS_OP 0
    # 000262  POP_JUMP_IF_FALSE 138 (to 276)
    # 000264  LOAD_FAST 1 (error)
    # 000266  LOAD_CONST 7 (No module named %s)
    # 000268  LOAD_FAST 0 (name)
    # 000270  BINARY_MODULO
    # 000272  CALL_FUNCTION 1
    # 000274  RAISE_VARARGS 1
    # 000276  LOAD_FAST 8 (spec)
    # 000278  RETURN_VALUE
