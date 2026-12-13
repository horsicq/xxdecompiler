# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K101 fixture: unpacking into a repeated throwaway name (the dead first store becomes POP_TOP on 3.14).'
def head(text):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 6; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (text)
    # 000004  LOAD_ATTR 1 (partition + NULL|self)
    # 000024  LOAD_CONST 1 (:)
    # 000026  CALL 1
    # 000034  UNPACK_SEQUENCE 3
    # 000038  STORE_FAST 1 (first)
    # 000040  POP_TOP
    # 000042  STORE_FAST 2 (_)
    # 000044  LOAD_FAST 1 (first)
    # 000046  RETURN_VALUE
def tail(text):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 11; 46 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (text)
    # 000004  LOAD_ATTR 1 (rpartition + NULL|self)
    # 000024  LOAD_CONST 1 (.)
    # 000026  CALL 1
    # 000034  UNPACK_SEQUENCE 3
    # 000038  POP_TOP
    # 000040  STORE_FAST_STORE_FAST 18 (_, last)
    # 000042  LOAD_FAST 2 (last)
    # 000044  RETURN_VALUE
def middle(row):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 16; 24 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (row)
    # 000004  UNPACK_SEQUENCE 5
    # 000008  STORE_FAST 1 (left)
    # 000010  POP_TOP
    # 000012  POP_TOP
    # 000014  STORE_FAST_STORE_FAST 35 (_, right)
    # 000016  LOAD_FAST_LOAD_FAST 19 (left, right)
    # 000018  BINARY_OP 0 (+)
    # 000022  RETURN_VALUE
def names(rows):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 21; 52 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (rows)
    # 000004  GET_ITER
    # 000006  FOR_ITER 18 (to 46)
    # 000010  UNPACK_SEQUENCE 3
    # 000014  STORE_FAST 1 (name)
    # 000016  POP_TOP
    # 000018  STORE_FAST 2 (_)
    # 000020  LOAD_GLOBAL 1 (print + NULL)
    # 000030  LOAD_FAST 1 (name)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 20 (to 6)
    # 000046  END_FOR
    # 000048  POP_TOP
    # 000050  RETURN_CONST 0 (None)
def tags(groups):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 26; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (set + NULL)
    # 000012  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000014  MAKE_FUNCTION
    # 000016  LOAD_FAST 0 (groups)
    # 000018  GET_ITER
    # 000020  CALL 0
    # 000028  CALL 1
    # 000036  RETURN_VALUE
    # child definition: creation site unknown inside fallback
    # tags.<locals>.<genexpr>
    # CPython 3.13, first line 27; 44 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  LOAD_FAST 0 (.0)
    # 000008  GET_ITER
    # 000010  FOR_ITER 10 (to 34)
    # 000014  UNPACK_SEQUENCE 3
    # 000018  STORE_FAST 1 (tag)
    # 000020  POP_TOP
    # 000022  STORE_FAST_LOAD_FAST 33 (_, tag)
    # 000024  YIELD_VALUE 0
    # 000026  RESUME 5
    # 000028  POP_TOP
    # 000030  JUMP_BACKWARD 12 (to 10)
    # 000034  END_FOR
    # 000036  POP_TOP
    # 000038  RETURN_CONST 0 (None)
    # 000040  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000042  RERAISE 1
    # exception table: 4 encoded bytes (validated)
    # exception bytes +0: 82 12 14 01
def nested(pair):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 30; 24 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (pair)
    # 000004  UNPACK_SEQUENCE 3
    # 000008  UNPACK_SEQUENCE 2
    # 000012  STORE_FAST 1 (key)
    # 000014  POP_TOP
    # 000016  POP_TOP
    # 000018  STORE_FAST 2 (_)
    # 000020  LOAD_FAST 1 (key)
    # 000022  RETURN_VALUE
def keep(row):
    a, b, _ = row
    return a, b
