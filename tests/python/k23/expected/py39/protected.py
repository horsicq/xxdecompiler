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
    # CPython 3.9, first line 10; 74 code bytes
    # 000000  SETUP_FINALLY 10 (to 12) | 000002  LOAD_FAST 0 (callback) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  JUMP_FORWARD 46 (to 58) | 000012  DUP_TOP | 000014  LOAD_GLOBAL 0 (LookupError) | 000016  JUMP_IF_NOT_EXC_MATCH 34 (to 34) | 000018  POP_TOP | 000020  POP_TOP | 000022  POP_TOP | 000024  LOAD_GLOBAL 1 (recover) | 000026  CALL_FUNCTION 0 | 000028  POP_TOP | 000030  POP_EXCEPT | 000032  JUMP_FORWARD 30 (to 64) | 000034  DUP_TOP | 000036  LOAD_GLOBAL 2 (ValueError) | 000038  JUMP_IF_NOT_EXC_MATCH 56 (to 56) | 000040  POP_TOP | 000042  POP_TOP | 000044  POP_TOP | 000046  LOAD_GLOBAL 3 (alternate) | 000048  CALL_FUNCTION 0 | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  JUMP_FORWARD 8 (to 64) | 000056  RERAISE | 000058  LOAD_GLOBAL 4 (success) | 000060  CALL_FUNCTION 0 | 000062  POP_TOP | 000064  LOAD_GLOBAL 5 (finish) | 000066  CALL_FUNCTION 0 | 000068  POP_TOP | 000070  LOAD_CONST 0 (None) | 000072  RETURN_VALUE | 
def cleanup(callback):
    try:
        callback()
    finally:
        finish()
    return None
def managed(manager, callback):
    with manager as resource:
        callback(resource)
    finish()
