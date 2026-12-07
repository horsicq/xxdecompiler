# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K79 fixture (for_break): original examples; compiled, never executed.'
def first_readable(names, read, fallback):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 6; 58 code bytes
    # 000000  LOAD_CONST 0 (None)
    # 000002  STORE_FAST 3 (data)
    # 000004  LOAD_FAST 0 (names)
    # 000006  GET_ITER
    # 000008  FOR_ITER 18 (to 46)
    # 000010  STORE_FAST 4 (name)
    # 000012  SETUP_FINALLY 7 (to 28)
    # 000014  LOAD_FAST 1 (read)
    # 000016  LOAD_FAST 4 (name)
    # 000018  CALL_FUNCTION 1
    # 000020  STORE_FAST 3 (data)
    # 000022  POP_BLOCK
    # 000024  POP_TOP
    # 000026  JUMP_FORWARD 9 (to 46)
    # 000028  DUP_TOP
    # 000030  LOAD_GLOBAL 0 (OSError)
    # 000032  JUMP_IF_NOT_EXC_MATCH 22 (to 44)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_ABSOLUTE 4 (to 8)
    # 000044  RERAISE 0
    # 000046  LOAD_FAST 3 (data)
    # 000048  POP_JUMP_IF_TRUE 27 (to 54)
    # 000050  LOAD_FAST 2 (fallback)
    # 000052  STORE_FAST 3 (data)
    # 000054  LOAD_FAST 3 (data)
    # 000056  RETURN_VALUE
def connect_any(addresses, connect):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 19; 60 code bytes
    # 000000  LOAD_CONST 0 (None)
    # 000002  STORE_FAST 2 (link)
    # 000004  LOAD_FAST 0 (addresses)
    # 000006  GET_ITER
    # 000008  FOR_ITER 23 (to 56)
    # 000010  STORE_FAST 3 (address)
    # 000012  SETUP_FINALLY 12 (to 38)
    # 000014  LOAD_FAST 1 (connect)
    # 000016  LOAD_FAST 3 (address)
    # 000018  CALL_FUNCTION 1
    # 000020  STORE_FAST 2 (link)
    # 000022  LOAD_FAST 2 (link)
    # 000024  LOAD_METHOD 0 (verify)
    # 000026  CALL_METHOD 0
    # 000028  POP_TOP
    # 000030  POP_BLOCK
    # 000032  POP_TOP
    # 000034  LOAD_FAST 2 (link)
    # 000036  RETURN_VALUE
    # 000038  DUP_TOP
    # 000040  LOAD_GLOBAL 1 (OSError)
    # 000042  JUMP_IF_NOT_EXC_MATCH 27 (to 54)
    # 000044  POP_TOP
    # 000046  POP_TOP
    # 000048  POP_TOP
    # 000050  POP_EXCEPT
    # 000052  JUMP_ABSOLUTE 4 (to 8)
    # 000054  RERAISE 0
    # 000056  LOAD_FAST 2 (link)
    # 000058  RETURN_VALUE
def probe(paths, opener, note):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 31; 78 code bytes
    # 000000  LOAD_FAST 0 (paths)
    # 000002  GET_ITER
    # 000004  FOR_ITER 32 (to 70)
    # 000006  STORE_FAST 3 (path)
    # 000008  SETUP_FINALLY 13 (to 36)
    # 000010  LOAD_FAST 1 (opener)
    # 000012  LOAD_FAST 3 (path)
    # 000014  CALL_FUNCTION 1
    # 000016  STORE_FAST 4 (handle)
    # 000018  LOAD_FAST 2 (note)
    # 000020  LOAD_FAST 3 (path)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_TOP
    # 000026  LOAD_FAST 4 (handle)
    # 000028  POP_BLOCK
    # 000030  ROT_TWO
    # 000032  POP_TOP
    # 000034  RETURN_VALUE
    # 000036  DUP_TOP
    # 000038  LOAD_GLOBAL 0 (FileNotFoundError)
    # 000040  JUMP_IF_NOT_EXC_MATCH 26 (to 52)
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  POP_TOP
    # 000048  POP_EXCEPT
    # 000050  JUMP_ABSOLUTE 2 (to 4)
    # 000052  DUP_TOP
    # 000054  LOAD_GLOBAL 1 (PermissionError)
    # 000056  JUMP_IF_NOT_EXC_MATCH 34 (to 68)
    # 000058  POP_TOP
    # 000060  POP_TOP
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  JUMP_ABSOLUTE 2 (to 4)
    # 000068  RERAISE 0
    # 000070  LOAD_GLOBAL 2 (LookupError)
    # 000072  LOAD_FAST 0 (paths)
    # 000074  CALL_FUNCTION 1
    # 000076  RAISE_VARARGS 1
