# INCOMPLETE Python module; marked fallback bodies are not recovered source
def foo(self, error, ordered_errors, vals, funct, Signals):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.6, first line 5; 94 code bytes
    # 000000  SETUP_LOOP 88 (to 90) | 000002  LOAD_FAST 2 (ordered_errors) | 000004  GET_ITER | 000006  FOR_ITER 80 (to 88) | 000008  STORE_FAST 1 (error) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 4 (funct) | 000014  LOAD_FAST 3 (vals) | 000016  CALL_FUNCTION_EX 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_FORWARD 58 (to 82) | 000024  DUP_TOP | 000026  LOAD_FAST 1 (error) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 44 (to 44) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  CONTINUE_LOOP 6 (to 6) | 000040  POP_EXCEPT | 000042  JUMP_ABSOLUTE 6 (to 6) | 000044  DUP_TOP | 000046  LOAD_FAST 5 (Signals) | 000048  COMPARE_OP 10 (exception match) | 000050  POP_JUMP_IF_FALSE 80 (to 80) | 000052  POP_TOP | 000054  STORE_FAST 6 (e) | 000056  POP_TOP | 000058  SETUP_FINALLY 10 (to 70) | 000060  LOAD_FAST 6 (e) | 000062  STORE_FAST 1 (error) | 000064  POP_BLOCK | 000066  POP_EXCEPT | 000068  LOAD_CONST 0 (None) | 000070  LOAD_CONST 0 (None) | 000072  STORE_FAST 6 (e) | 000074  DELETE_FAST 6 (e) | 000076  END_FINALLY | 000078  JUMP_ABSOLUTE 6 (to 6) | 000080  END_FINALLY | 000082  LOAD_CONST 1 (5) | 000084  STORE_FAST 1 (error) | 000086  JUMP_ABSOLUTE 6 (to 6) | 000088  POP_BLOCK | 000090  LOAD_CONST 0 (None) | 000092  RETURN_VALUE | 
def foo2(self, error, ordered_errors, vals, funct, Signals):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.6, first line 16; 80 code bytes
    # 000000  SETUP_LOOP 74 (to 76) | 000002  LOAD_FAST 2 (ordered_errors) | 000004  GET_ITER | 000006  FOR_ITER 66 (to 74) | 000008  STORE_FAST 1 (error) | 000010  SETUP_EXCEPT 12 (to 24) | 000012  LOAD_FAST 4 (funct) | 000014  LOAD_FAST 3 (vals) | 000016  CALL_FUNCTION_EX 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  JUMP_FORWARD 44 (to 68) | 000024  DUP_TOP | 000026  LOAD_FAST 1 (error) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_FALSE 44 (to 44) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  CONTINUE_LOOP 6 (to 6) | 000040  POP_EXCEPT | 000042  JUMP_ABSOLUTE 6 (to 6) | 000044  DUP_TOP | 000046  LOAD_FAST 5 (Signals) | 000048  COMPARE_OP 10 (exception match) | 000050  POP_JUMP_IF_FALSE 66 (to 66) | 000052  POP_TOP | 000054  POP_TOP | 000056  POP_TOP | 000058  LOAD_CONST 1 (7) | 000060  STORE_FAST 1 (error) | 000062  POP_EXCEPT | 000064  JUMP_ABSOLUTE 6 (to 6) | 000066  END_FINALLY | 000068  LOAD_CONST 2 (5) | 000070  STORE_FAST 1 (error) | 000072  JUMP_ABSOLUTE 6 (to 6) | 000074  POP_BLOCK | 000076  LOAD_CONST 0 (None) | 000078  RETURN_VALUE | 
def foo3(ordered_errors, funct, Signals):
    for error in ordered_errors:
        try:
            funct()
        except Signals as e:
            error = e
        else:
            error = 5
    return None
