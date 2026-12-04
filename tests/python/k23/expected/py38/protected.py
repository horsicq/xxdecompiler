# INCOMPLETE Python module; marked fallback bodies are not recovered source
def guarded(callback):
    try:
        value = callback()
    except LookupError:
        value = 5
    return value
def multiple(callback):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.8, first line 10; 78 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (callback) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  JUMP_FORWARD 50 (to 62) | 000012  DUP_TOP | 000014  LOAD_GLOBAL 0 (LookupError) | 000016  COMPARE_OP 10 (exception match) | 000018  POP_JUMP_IF_FALSE 36 (to 36) | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_TOP | 000026  LOAD_GLOBAL 1 (recover) | 000028  CALL_FUNCTION 0 | 000030  POP_TOP | 000032  POP_EXCEPT | 000034  JUMP_FORWARD 32 (to 68) | 000036  DUP_TOP | 000038  LOAD_GLOBAL 2 (ValueError) | 000040  COMPARE_OP 10 (exception match) | 000042  POP_JUMP_IF_FALSE 60 (to 60) | 000044  POP_TOP | 000046  POP_TOP | 000048  POP_TOP | 000050  LOAD_GLOBAL 3 (alternate) | 000052  CALL_FUNCTION 0 | 000054  POP_TOP | 000056  POP_EXCEPT | 000058  JUMP_FORWARD 8 (to 68) | 000060  END_FINALLY | 000062  LOAD_GLOBAL 4 (success) | 000064  CALL_FUNCTION 0 | 000066  POP_TOP | 000068  LOAD_GLOBAL 5 (finish) | 000070  CALL_FUNCTION 0 | 000072  POP_TOP | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def cleanup(callback):
    try:
        callback()
    finally:
        finish()
def managed(manager, callback):
    with manager as resource:
        callback(resource)
    finish()
