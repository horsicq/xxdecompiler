# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Controls for the single-fact edits closed after the K76 review.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def parse_items(text, end, scan, skip, fail):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.12, first line 9; 286 code bytes
    # 000000  RESUME 0
    # 000002  BUILD_LIST 0
    # 000004  STORE_FAST 5 (values)
    # 000006  LOAD_FAST 0 (text)
    # 000008  LOAD_FAST 1 (end)
    # 000010  LOAD_FAST 1 (end)
    # 000012  LOAD_CONST 1 (1)
    # 000014  BINARY_OP 0 (+)
    # 000018  BINARY_SLICE
    # 000020  STORE_FAST 6 (nextchar)
    # 000022  LOAD_FAST 6 (nextchar)
    # 000024  LOAD_CONST 2 (])
    # 000026  COMPARE_OP 40 (==)
    # 000030  POP_JUMP_IF_FALSE 7 (to 46)
    # 000032  LOAD_FAST 5 (values)
    # 000034  LOAD_FAST 1 (end)
    # 000036  LOAD_CONST 1 (1)
    # 000038  BINARY_OP 0 (+)
    # 000042  BUILD_TUPLE 2
    # 000044  RETURN_VALUE
    # 000046  NOP
    # 000048  NOP
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST 2 (scan)
    # 000054  LOAD_FAST 0 (text)
    # 000056  LOAD_FAST 1 (end)
    # 000058  CALL 2
    # 000066  UNPACK_SEQUENCE 2
    # 000070  STORE_FAST 7 (value)
    # 000072  STORE_FAST 1 (end)
    # 000074  LOAD_FAST 5 (values)
    # 000076  LOAD_ATTR 5 (NULL|self + append)
    # 000096  LOAD_FAST 7 (value)
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  LOAD_FAST 0 (text)
    # 000110  LOAD_FAST 1 (end)
    # 000112  LOAD_FAST 1 (end)
    # 000114  LOAD_CONST 1 (1)
    # 000116  BINARY_OP 0 (+)
    # 000120  BINARY_SLICE
    # 000122  STORE_FAST 6 (nextchar)
    # 000124  LOAD_FAST 1 (end)
    # 000126  LOAD_CONST 1 (1)
    # 000128  BINARY_OP 13 (+=)
    # 000132  STORE_FAST 1 (end)
    # 000134  LOAD_FAST 6 (nextchar)
    # 000136  LOAD_CONST 2 (])
    # 000138  COMPARE_OP 40 (==)
    # 000142  POP_JUMP_IF_FALSE 5 (to 154)
    # 000144  NOP
    # 000146  LOAD_FAST 5 (values)
    # 000148  LOAD_FAST 1 (end)
    # 000150  BUILD_TUPLE 2
    # 000152  RETURN_VALUE
    # 000154  LOAD_FAST 6 (nextchar)
    # 000156  LOAD_CONST 4 (,)
    # 000158  COMPARE_OP 55 (!=)
    # 000162  POP_JUMP_IF_FALSE 13 (to 190)
    # 000164  PUSH_NULL
    # 000166  LOAD_FAST 4 (fail)
    # 000168  LOAD_CONST 5 (delimiter)
    # 000170  LOAD_FAST 0 (text)
    # 000172  LOAD_FAST 1 (end)
    # 000174  LOAD_CONST 1 (1)
    # 000176  BINARY_OP 10 (-)
    # 000180  CALL 3
    # 000188  RAISE_VARARGS 1
    # 000190  PUSH_NULL
    # 000192  LOAD_FAST 3 (skip)
    # 000194  LOAD_FAST 0 (text)
    # 000196  LOAD_FAST 1 (end)
    # 000198  CALL 2
    # 000206  POP_TOP
    # 000208  JUMP_BACKWARD 81 (to 48)
    # 000210  PUSH_EXC_INFO
    # 000212  LOAD_GLOBAL 0 (StopIteration)
    # 000222  CHECK_EXC_MATCH
    # 000224  POP_JUMP_IF_FALSE 26 (to 278)
    # 000226  STORE_FAST 8 (err)
    # 000228  PUSH_NULL
    # 000230  LOAD_FAST 4 (fail)
    # 000232  LOAD_CONST 3 (value)
    # 000234  LOAD_FAST 0 (text)
    # 000236  LOAD_FAST 8 (err)
    # 000238  LOAD_ATTR 2 (value)
    # 000258  CALL 3
    # 000266  LOAD_CONST 0 (None)
    # 000268  RAISE_VARARGS 2
    # 000270  LOAD_CONST 0 (None)
    # 000272  STORE_FAST 8 (err)
    # 000274  DELETE_FAST 8 (err)
    # 000276  RERAISE 1
    # 000278  RERAISE 0
    # 000280  COPY 3
    # 000282  POP_EXCEPT
    # 000284  RERAISE 1
    # exception table: 23 encoded bytes (validated)
    # exception bytes +0: 99 0c 41 29 00 c1 29 09 42 0c 03 c1 32 15 42 07
    # exception bytes +16: 03 c2 07 05 42 0c 03
def reap(pending, data):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # try/except region, exit continuation or exact handler cleanup is not proven
    ...
    # CPython 3.12, first line 30; 114 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (pending)
    # 000004  LOAD_ATTR 0 (pop)
    # 000024  STORE_FAST 2 (pop)
    # 000026  NOP
    # 000028  NOP
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 2 (pop)
    # 000034  CALL 0
    # 000042  STORE_FAST 3 (key)
    # 000044  NOP
    # 000046  LOAD_FAST 1 (data)
    # 000048  LOAD_FAST 3 (key)
    # 000050  DELETE_SUBSCR
    # 000052  JUMP_BACKWARD 13 (to 28)
    # 000054  PUSH_EXC_INFO
    # 000056  LOAD_GLOBAL 2 (IndexError)
    # 000066  CHECK_EXC_MATCH
    # 000068  POP_JUMP_IF_FALSE 3 (to 76)
    # 000070  POP_TOP
    # 000072  POP_EXCEPT
    # 000074  RETURN_CONST 0 (None)
    # 000076  RERAISE 0
    # 000078  COPY 3
    # 000080  POP_EXCEPT
    # 000082  RERAISE 1
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 4 (KeyError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 3 (to 106)
    # 000100  POP_TOP
    # 000102  POP_EXCEPT
    # 000104  JUMP_BACKWARD 27 (to 52)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 8f 07 1b 00 97 03 2a 00 9b 09 27 03 a6 01 27 03
    # exception bytes +16: aa 09 36 03 b5 01 36 03
def loop_after_try(first, second, third, test):
    first()
    try:
        second()
    except ValueError:
        pass
    while True:
        if test():
            continue
        third()
def loop_in_handler(first, second, third, test, stop):
    first()
    try:
        second()
    except ValueError:
        while True:
            if test():
                continue
            if stop():
                return 1
            third()
def nested_forever(flag, test, effect, after):
    while True:
        if flag():
            while True:
                if test():
                    continue
                effect()
        after()
def else_leaves(source, effect):
    try:
        value = effect(source)
    except ValueError:
        raise KeyError from None
    effect(value)
    if value == 1:
        return value
    if value != 2:
        raise KeyError
    return 3
def branch_then_pass(flag, show):
    try:
        if flag:
            show(flag)
        else:
            show(0)
    except ValueError:
        return 1
    show(2)
    return None
