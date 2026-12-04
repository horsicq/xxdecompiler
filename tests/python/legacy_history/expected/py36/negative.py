# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dead_store():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.6, first line 3; 12 code bytes
    # 000000  LOAD_GLOBAL 0 (ValueError) | 000002  RAISE_VARARGS 1 | 000004  LOAD_CONST 1 (73) | 000006  STORE_FAST 0 (hidden) | 000008  LOAD_CONST 0 (None) | 000010  RETURN_VALUE | 
def folded_arithmetic():
    return 3 + 5 * 7
def signed_zero(flag, consume):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.6, first line 12; 26 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 14 (to 14) | 000004  LOAD_FAST 1 (consume) | 000006  LOAD_CONST 5 (<marshal kind 14, count 2>) | 000008  CALL_FUNCTION 1 | 000010  POP_TOP | 000012  JUMP_FORWARD 8 (to 22) | 000014  LOAD_FAST 1 (consume) | 000016  LOAD_CONST 6 (<marshal kind 14, count 2>) | 000018  CALL_FUNCTION 1 | 000020  POP_TOP | 000022  LOAD_CONST 0 (None) | 000024  RETURN_VALUE | 
def empty_cycle(trigger):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy dead backward edge has no live loop-header provenance
    ...
    # CPython 3.6, first line 19; 20 code bytes
    # 000000  SETUP_LOOP 14 (to 16) | 000002  LOAD_FAST 0 (trigger) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  LOAD_GLOBAL 0 (RuntimeError) | 000010  RAISE_VARARGS 1 | 000012  JUMP_ABSOLUTE 2 (to 2) | 000014  POP_BLOCK | 000016  LOAD_CONST 0 (None) | 000018  RETURN_VALUE | 
def expanded_call(flag, factory, keywords):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy empty positional tuple needs expanded-call compiler-history recovery
    ...
    # CPython 3.6, first line 25; 22 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 14 (to 14) | 000004  LOAD_FAST 1 (factory) | 000006  BUILD_TUPLE 0 | 000008  LOAD_FAST 2 (keywords) | 000010  CALL_FUNCTION_EX 1 | 000012  RETURN_VALUE | 000014  LOAD_GLOBAL 0 (ValueError) | 000016  RAISE_VARARGS 1 | 000018  LOAD_CONST 0 (None) | 000020  RETURN_VALUE | 
def wide_folded_table():
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy single-line statement would add a 255 line-table byte and undo peephole constant folding
    ...
    # CPython 3.6, first line 32; 152 code bytes
    # 000000  LOAD_CONST 15 (<marshal kind 14, count 2>) | 000002  LOAD_CONST 16 (<marshal kind 14, count 2>) | 000004  BUILD_LIST 1 | 000006  LOAD_CONST 17 (<marshal kind 14, count 2>) | 000008  LOAD_CONST 18 (<marshal kind 14, count 2>) | 000010  BUILD_LIST 1 | 000012  LOAD_CONST 19 (<marshal kind 14, count 2>) | 000014  LOAD_CONST 20 (<marshal kind 14, count 2>) | 000016  BUILD_LIST 1 | 000018  LOAD_CONST 21 (<marshal kind 14, count 2>) | 000020  LOAD_CONST 22 (<marshal kind 14, count 2>) | 000022  BUILD_LIST 1 | 000024  LOAD_CONST 23 (<marshal kind 14, count 2>) | 000026  LOAD_CONST 24 (<marshal kind 14, count 2>) | 000028  BUILD_LIST 1 | 000030  LOAD_CONST 25 (<marshal kind 14, count 2>) | 000032  LOAD_CONST 26 (<marshal kind 14, count 2>) | 000034  BUILD_LIST 1 | 000036  LOAD_CONST 27 (<marshal kind 14, count 2>) | 000038  LOAD_CONST 28 (<marshal kind 14, count 2>) | 000040  BUILD_LIST 1 | 000042  LOAD_CONST 29 (<marshal kind 14, count 2>) | 000044  LOAD_CONST 30 (<marshal kind 14, count 2>) | 000046  BUILD_LIST 1 | 000048  LOAD_CONST 31 (<marshal kind 14, count 2>) | 000050  LOAD_CONST 32 (<marshal kind 14, count 2>) | 000052  BUILD_LIST 1 | 000054  LOAD_CONST 33 (<marshal kind 14, count 2>) | 000056  LOAD_CONST 34 (<marshal kind 14, count 2>) | 000058  BUILD_LIST 1 | 000060  LOAD_CONST 35 (<marshal kind 14, count 2>) | 000062  LOAD_CONST 36 (<marshal kind 14, count 2>) | 000064  BUILD_LIST 1 | 000066  LOAD_CONST 37 (<marshal kind 14, count 2>) | 000068  LOAD_CONST 38 (<marshal kind 14, count 2>) | 000070  BUILD_LIST 1 | 000072  LOAD_CONST 39 (<marshal kind 14, count 2>) | 000074  LOAD_CONST 40 (<marshal kind 14, count 2>) | 000076  BUILD_LIST 1 | 000078  LOAD_CONST 41 (<marshal kind 14, count 2>) | 000080  LOAD_CONST 42 (<marshal kind 14, count 2>) | 000082  BUILD_LIST 1 | 000084  LOAD_CONST 43 (<marshal kind 14, count 2>) | 000086  LOAD_CONST 44 (<marshal kind 14, count 2>) | 000088  BUILD_LIST 1 | 000090  LOAD_CONST 45 (<marshal kind 14, count 2>) | 000092  LOAD_CONST 46 (<marshal kind 14, count 2>) | 000094  BUILD_LIST 1 | 000096  LOAD_CONST 47 (<marshal kind 14, count 2>) | 000098  LOAD_CONST 48 (<marshal kind 14, count 2>) | 000100  BUILD_LIST 1 | 000102  LOAD_CONST 49 (<marshal kind 14, count 2>) | 000104  LOAD_CONST 50 (<marshal kind 14, count 2>) | 000106  BUILD_LIST 1 | 000108  LOAD_CONST 51 (<marshal kind 14, count 2>) | 000110  LOAD_CONST 52 (<marshal kind 14, count 2>) | 000112  BUILD_LIST 1 | 000114  LOAD_CONST 53 (<marshal kind 14, count 2>) | 000116  LOAD_CONST 54 (<marshal kind 14, count 2>) | 000118  BUILD_LIST 1 | 000120  LOAD_CONST 55 (<marshal kind 14, count 2>) | 000122  LOAD_CONST 56 (<marshal kind 14, count 2>) | 000124  BUILD_LIST 1 | 000126  LOAD_CONST 57 (<marshal kind 14, count 2>) | 000128  LOAD_CONST 58 (<marshal kind 14, count 2>) | 000130  BUILD_LIST 1 | 000132  LOAD_CONST 59 (<marshal kind 14, count 2>) | 000134  LOAD_CONST 60 (<marshal kind 14, count 2>) | 000136  BUILD_LIST 1 | 000138  LOAD_CONST 61 (<marshal kind 14, count 2>) | 000140  LOAD_CONST 62 (<marshal kind 14, count 2>) | 000142  BUILD_LIST 1 | 000144  BUILD_MAP 24 | 000146  STORE_FAST 0 (table) | 000148  LOAD_FAST 0 (table) | 000150  RETURN_VALUE | 
