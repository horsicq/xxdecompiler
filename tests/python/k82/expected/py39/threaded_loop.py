# INCOMPLETE Python module; marked fallback bodies are not recovered source
def serve(flag, poll, state):
    if flag:
        while True:
            poll()
    else:
        state = 1
    return state
def guarded(flag, poll, state):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.9, first line 16; 50 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 42 (to 42) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_FAST 1 (poll) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_ABSOLUTE 4 (to 4) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 0 (OSError) | 000020  JUMP_IF_NOT_EXC_MATCH 36 (to 36) | 000022  POP_TOP | 000024  POP_TOP | 000026  POP_TOP | 000028  LOAD_CONST 1 (1) | 000030  STORE_FAST 2 (state) | 000032  POP_EXCEPT | 000034  JUMP_ABSOLUTE 4 (to 4) | 000036  RERAISE | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  JUMP_FORWARD 4 (to 46) | 000042  LOAD_CONST 2 (2) | 000044  STORE_FAST 2 (state) | 000046  LOAD_FAST 2 (state) | 000048  RETURN_VALUE | 
def forever(flag, poll, state):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # legacy try normal exit is not JUMP_FORWARD
    ...
    # CPython 3.9, first line 28; 44 code bytes
    # 000000  LOAD_FAST 0 (flag) | 000002  POP_JUMP_IF_FALSE 40 (to 40) | 000004  SETUP_FINALLY 10 (to 16) | 000006  LOAD_FAST 1 (poll) | 000008  CALL_FUNCTION 0 | 000010  POP_TOP | 000012  POP_BLOCK | 000014  JUMP_ABSOLUTE 4 (to 4) | 000016  DUP_TOP | 000018  LOAD_GLOBAL 0 (OSError) | 000020  JUMP_IF_NOT_EXC_MATCH 36 (to 36) | 000022  POP_TOP | 000024  POP_TOP | 000026  POP_TOP | 000028  LOAD_CONST 1 (3) | 000030  STORE_FAST 2 (state) | 000032  POP_EXCEPT | 000034  JUMP_ABSOLUTE 4 (to 4) | 000036  RERAISE | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  LOAD_FAST 2 (state) | 000042  RETURN_VALUE | 
