# INCOMPLETE Python module; marked fallback bodies are not recovered source
# legacy try normal exit is not JUMP_FORWARD
...
# CPython 3.8, first line 4; 60 code bytes
# 000000  LOAD_BUILD_CLASS | 000002  LOAD_CONST 0 (<marshal kind 19, count 0>) | 000004  LOAD_CONST 1 (Spinner) | 000006  MAKE_FUNCTION 0 | 000008  LOAD_CONST 1 (Spinner) | 000010  CALL_FUNCTION 2 | 000012  STORE_NAME 0 (Spinner) | 000014  LOAD_CONST 2 (<marshal kind 19, count 0>) | 000016  LOAD_CONST 3 (wait_forever) | 000018  MAKE_FUNCTION 0 | 000020  STORE_NAME 1 (wait_forever) | 000022  SETUP_FINALLY 10 (to 34) | 000024  LOAD_NAME 2 (prepare) | 000026  CALL_FUNCTION 0 | 000028  POP_TOP | 000030  POP_BLOCK | 000032  JUMP_ABSOLUTE 54 (to 54) | 000034  DUP_TOP | 000036  LOAD_NAME 3 (RuntimeError) | 000038  COMPARE_OP 10 (exception match) | 000040  POP_JUMP_IF_FALSE 52 (to 52) | 000042  POP_TOP | 000044  POP_TOP | 000046  POP_TOP | 000048  POP_EXCEPT | 000050  JUMP_ABSOLUTE 54 (to 54) | 000052  END_FINALLY | 000054  JUMP_ABSOLUTE 54 (to 54) | 000056  LOAD_CONST 4 (None) | 000058  RETURN_VALUE | 
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Spinner:
    ticks = 0
    while True:
        pass
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def wait_forever():
    while True:
        pass
