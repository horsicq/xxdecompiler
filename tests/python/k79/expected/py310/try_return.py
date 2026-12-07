# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K79 fixture (try_return): original examples; compiled, never executed.'
def owner_of(target, name, modules, lookup):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 6; 74 code bytes
    # 000000  LOAD_FAST 2 (modules)
    # 000002  GET_ITER
    # 000004  FOR_ITER 32 (to 70)
    # 000006  UNPACK_SEQUENCE 2
    # 000008  STORE_FAST 4 (label)
    # 000010  STORE_FAST 5 (module)
    # 000012  LOAD_FAST 5 (module)
    # 000014  LOAD_CONST 0 (None)
    # 000016  IS_OP 0
    # 000018  POP_JUMP_IF_FALSE 11 (to 22)
    # 000020  JUMP_ABSOLUTE 2 (to 4)
    # 000022  SETUP_FINALLY 14 (to 52)
    # 000024  LOAD_FAST 3 (lookup)
    # 000026  LOAD_FAST 5 (module)
    # 000028  LOAD_FAST 1 (name)
    # 000030  CALL_FUNCTION 2
    # 000032  LOAD_FAST 0 (target)
    # 000034  IS_OP 0
    # 000036  POP_JUMP_IF_FALSE 24 (to 48)
    # 000038  LOAD_FAST 4 (label)
    # 000040  POP_BLOCK
    # 000042  ROT_TWO
    # 000044  POP_TOP
    # 000046  RETURN_VALUE
    # 000048  POP_BLOCK
    # 000050  JUMP_ABSOLUTE 2 (to 4)
    # 000052  DUP_TOP
    # 000054  LOAD_GLOBAL 0 (AttributeError)
    # 000056  JUMP_IF_NOT_EXC_MATCH 34 (to 68)
    # 000058  POP_TOP
    # 000060  POP_TOP
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  JUMP_ABSOLUTE 2 (to 4)
    # 000068  RERAISE 0
    # 000070  LOAD_CONST 1 (__main__)
    # 000072  RETURN_VALUE
def first_number(texts, parse):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 18; 54 code bytes
    # 000000  LOAD_FAST 0 (texts)
    # 000002  GET_ITER
    # 000004  FOR_ITER 22 (to 50)
    # 000006  STORE_FAST 2 (text)
    # 000008  SETUP_FINALLY 11 (to 32)
    # 000010  LOAD_FAST 1 (parse)
    # 000012  LOAD_FAST 2 (text)
    # 000014  CALL_FUNCTION 1
    # 000016  STORE_FAST 3 (value)
    # 000018  LOAD_FAST 3 (value)
    # 000020  LOAD_CONST 1 (1)
    # 000022  BINARY_ADD
    # 000024  POP_BLOCK
    # 000026  ROT_TWO
    # 000028  POP_TOP
    # 000030  RETURN_VALUE
    # 000032  DUP_TOP
    # 000034  LOAD_GLOBAL 0 (ValueError)
    # 000036  JUMP_IF_NOT_EXC_MATCH 24 (to 48)
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  POP_EXCEPT
    # 000046  JUMP_ABSOLUTE 2 (to 4)
    # 000048  RERAISE 0
    # 000050  LOAD_CONST 2 (0)
    # 000052  RETURN_VALUE
def find_entry(table, keys, default):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 28; 86 code bytes
    # 000000  LOAD_FAST 1 (keys)
    # 000002  GET_ITER
    # 000004  FOR_ITER 38 (to 82)
    # 000006  STORE_FAST 3 (key)
    # 000008  SETUP_FINALLY 6 (to 22)
    # 000010  LOAD_FAST 0 (table)
    # 000012  LOAD_FAST 3 (key)
    # 000014  BINARY_SUBSCR
    # 000016  STORE_FAST 4 (entry)
    # 000018  POP_BLOCK
    # 000020  JUMP_FORWARD 9 (to 40)
    # 000022  DUP_TOP
    # 000024  LOAD_GLOBAL 0 (KeyError)
    # 000026  JUMP_IF_NOT_EXC_MATCH 19 (to 38)
    # 000028  POP_TOP
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  POP_EXCEPT
    # 000036  JUMP_ABSOLUTE 2 (to 4)
    # 000038  RERAISE 0
    # 000040  SETUP_FINALLY 11 (to 64)
    # 000042  LOAD_FAST 4 (entry)
    # 000044  LOAD_ATTR 1 (live)
    # 000046  POP_JUMP_IF_FALSE 30 (to 60)
    # 000048  LOAD_FAST 4 (entry)
    # 000050  LOAD_ATTR 2 (value)
    # 000052  POP_BLOCK
    # 000054  ROT_TWO
    # 000056  POP_TOP
    # 000058  RETURN_VALUE
    # 000060  POP_BLOCK
    # 000062  JUMP_ABSOLUTE 2 (to 4)
    # 000064  DUP_TOP
    # 000066  LOAD_GLOBAL 3 (AttributeError)
    # 000068  JUMP_IF_NOT_EXC_MATCH 40 (to 80)
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  JUMP_ABSOLUTE 2 (to 4)
    # 000080  RERAISE 0
    # 000082  LOAD_FAST 2 (default)
    # 000084  RETURN_VALUE
def lookup_any(mods, name, obj, strict):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 42; 86 code bytes
    # 000000  LOAD_FAST 0 (mods)
    # 000002  GET_ITER
    # 000004  FOR_ITER 38 (to 82)
    # 000006  UNPACK_SEQUENCE 2
    # 000008  STORE_FAST 4 (key)
    # 000010  STORE_FAST 5 (module)
    # 000012  LOAD_FAST 3 (strict)
    # 000014  POP_JUMP_IF_FALSE 13 (to 26)
    # 000016  LOAD_FAST 5 (module)
    # 000018  LOAD_METHOD 0 (check)
    # 000020  CALL_METHOD 0
    # 000022  POP_TOP
    # 000024  JUMP_FORWARD 4 (to 34)
    # 000026  LOAD_FAST 5 (module)
    # 000028  LOAD_METHOD 1 (relax)
    # 000030  CALL_METHOD 0
    # 000032  POP_TOP
    # 000034  SETUP_FINALLY 14 (to 64)
    # 000036  LOAD_FAST 5 (module)
    # 000038  LOAD_METHOD 2 (lookup)
    # 000040  LOAD_FAST 1 (name)
    # 000042  CALL_METHOD 1
    # 000044  LOAD_FAST 2 (obj)
    # 000046  IS_OP 0
    # 000048  POP_JUMP_IF_FALSE 30 (to 60)
    # 000050  LOAD_FAST 4 (key)
    # 000052  POP_BLOCK
    # 000054  ROT_TWO
    # 000056  POP_TOP
    # 000058  RETURN_VALUE
    # 000060  POP_BLOCK
    # 000062  JUMP_ABSOLUTE 2 (to 4)
    # 000064  DUP_TOP
    # 000066  LOAD_GLOBAL 3 (AttributeError)
    # 000068  JUMP_IF_NOT_EXC_MATCH 40 (to 80)
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  JUMP_ABSOLUTE 2 (to 4)
    # 000080  RERAISE 0
    # 000082  LOAD_CONST 0 (None)
    # 000084  RETURN_VALUE
