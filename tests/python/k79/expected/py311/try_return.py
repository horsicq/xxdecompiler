# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K79 fixture (try_return): original examples; compiled, never executed.'
def owner_of(target, name, modules, lookup):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 6; 98 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (modules)
    # 000004  GET_ITER
    # 000006  FOR_ITER 43 (to 94)
    # 000008  UNPACK_SEQUENCE 2
    # 000012  STORE_FAST 4 (label)
    # 000014  STORE_FAST 5 (module)
    # 000016  LOAD_FAST 5 (module)
    # 000018  POP_JUMP_FORWARD_IF_NOT_NONE 1 (to 22)
    # 000020  JUMP_BACKWARD 8 (to 6)
    # 000022  NOP
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST 3 (lookup)
    # 000028  LOAD_FAST 5 (module)
    # 000030  LOAD_FAST 1 (name)
    # 000032  PRECALL 2
    # 000036  CALL 2
    # 000046  LOAD_FAST 0 (target)
    # 000048  IS_OP 0
    # 000050  POP_JUMP_FORWARD_IF_FALSE 4 (to 60)
    # 000052  LOAD_FAST 4 (label)
    # 000054  SWAP 2
    # 000056  POP_TOP
    # 000058  RETURN_VALUE
    # 000060  JUMP_BACKWARD 28 (to 6)
    # 000062  PUSH_EXC_INFO
    # 000064  LOAD_GLOBAL 0 (AttributeError)
    # 000076  CHECK_EXC_MATCH
    # 000078  POP_JUMP_FORWARD_IF_FALSE 3 (to 86)
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  JUMP_BACKWARD 40 (to 6)
    # 000086  RERAISE 0
    # 000088  COPY 3
    # 000090  POP_EXCEPT
    # 000092  RERAISE 1
    # 000094  LOAD_CONST 1 (__main__)
    # 000096  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 8c 0f 1f 02 9f 0a 2c 05 ab 01 2c 05
def first_number(texts, parse):
    for text in texts:
        try:
            value = parse(text)
            return value + 1
        except ValueError:
            continue
    return 0
def find_entry(table, keys, default):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 28; 134 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (keys)
    # 000004  GET_ITER
    # 000006  FOR_ITER 61 (to 130)
    # 000008  STORE_FAST 3 (key)
    # 000010  NOP
    # 000012  LOAD_FAST 0 (table)
    # 000014  LOAD_FAST 3 (key)
    # 000016  BINARY_SUBSCR
    # 000026  STORE_FAST 4 (entry)
    # 000028  JUMP_FORWARD 16 (to 62)
    # 000030  PUSH_EXC_INFO
    # 000032  LOAD_GLOBAL 0 (KeyError)
    # 000044  CHECK_EXC_MATCH
    # 000046  POP_JUMP_FORWARD_IF_FALSE 3 (to 54)
    # 000048  POP_TOP
    # 000050  POP_EXCEPT
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  RERAISE 0
    # 000056  COPY 3
    # 000058  POP_EXCEPT
    # 000060  RERAISE 1
    # 000062  NOP
    # 000064  LOAD_FAST 4 (entry)
    # 000066  LOAD_ATTR 1 (live)
    # 000076  POP_JUMP_FORWARD_IF_FALSE 9 (to 96)
    # 000078  LOAD_FAST 4 (entry)
    # 000080  LOAD_ATTR 2 (value)
    # 000090  SWAP 2
    # 000092  POP_TOP
    # 000094  RETURN_VALUE
    # 000096  JUMP_BACKWARD 46 (to 6)
    # 000098  PUSH_EXC_INFO
    # 000100  LOAD_GLOBAL 6 (AttributeError)
    # 000112  CHECK_EXC_MATCH
    # 000114  POP_JUMP_FORWARD_IF_FALSE 3 (to 122)
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  JUMP_BACKWARD 58 (to 6)
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # 000130  LOAD_FAST 2 (default)
    # 000132  RETURN_VALUE
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 86 08 0f 02 8f 0a 1c 05 9b 01 1c 05 a0 0d 31 02
    # exception bytes +16: b1 0a 3e 05 bd 01 3e 05
def lookup_any(mods, name, obj, strict):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 42; 196 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (mods)
    # 000004  GET_ITER
    # 000006  FOR_ITER 92 (to 192)
    # 000008  UNPACK_SEQUENCE 2
    # 000012  STORE_FAST 4 (key)
    # 000014  STORE_FAST 5 (module)
    # 000016  LOAD_FAST 3 (strict)
    # 000018  POP_JUMP_FORWARD_IF_FALSE 21 (to 62)
    # 000020  LOAD_FAST 5 (module)
    # 000022  LOAD_METHOD 0 (check)
    # 000044  PRECALL 0
    # 000048  CALL 0
    # 000058  POP_TOP
    # 000060  JUMP_FORWARD 20 (to 102)
    # 000062  LOAD_FAST 5 (module)
    # 000064  LOAD_METHOD 1 (relax)
    # 000086  PRECALL 0
    # 000090  CALL 0
    # 000100  POP_TOP
    # 000102  NOP
    # 000104  LOAD_FAST 5 (module)
    # 000106  LOAD_METHOD 2 (lookup)
    # 000128  LOAD_FAST 1 (name)
    # 000130  PRECALL 1
    # 000134  CALL 1
    # 000144  LOAD_FAST 2 (obj)
    # 000146  IS_OP 0
    # 000148  POP_JUMP_FORWARD_IF_FALSE 4 (to 158)
    # 000150  LOAD_FAST 4 (key)
    # 000152  SWAP 2
    # 000154  POP_TOP
    # 000156  RETURN_VALUE
    # 000158  JUMP_BACKWARD 77 (to 6)
    # 000160  PUSH_EXC_INFO
    # 000162  LOAD_GLOBAL 6 (AttributeError)
    # 000174  CHECK_EXC_MATCH
    # 000176  POP_JUMP_FORWARD_IF_FALSE 3 (to 184)
    # 000178  POP_TOP
    # 000180  POP_EXCEPT
    # 000182  JUMP_BACKWARD 89 (to 6)
    # 000184  RERAISE 0
    # 000186  COPY 3
    # 000188  POP_EXCEPT
    # 000190  RERAISE 1
    # 000192  LOAD_CONST 0 (None)
    # 000194  RETURN_VALUE
    # exception table: 17 encoded bytes (validated)
    # exception bytes +0: b4 18 41 10 02 c1 10 0a 41 1d 05 c1 1c 01 41 1d
    # exception bytes +16: 05
