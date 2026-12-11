# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K89: statements that leave a try/finally body (the 3.8 CALL_FINALLY protocol).'
def call_return(fetch, release):
    try:
        return fetch()
    finally:
        release()
def guarded_return(fetch, release, ready):
    try:
        if ready:
            return fetch(ready)
        release(ready)
    finally:
        release(None)
    return None
def value_return(fetch, release, ready):
    try:
        return fetch(1) if ready else fetch(2)
    finally:
        release()
def handler_in_final(fetch, release):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.9, first line 29; 78 code bytes
    # 000000  SETUP_FINALLY 40 (to 42) | 000002  LOAD_FAST 0 (fetch) | 000004  CALL_FUNCTION 0 | 000006  POP_TOP | 000008  POP_BLOCK | 000010  SETUP_FINALLY 10 (to 22) | 000012  LOAD_FAST 1 (release) | 000014  CALL_FUNCTION 0 | 000016  POP_TOP | 000018  POP_BLOCK | 000020  JUMP_ABSOLUTE 74 (to 74) | 000022  DUP_TOP | 000024  LOAD_GLOBAL 0 (ValueError) | 000026  JUMP_IF_NOT_EXC_MATCH 38 (to 38) | 000028  POP_TOP | 000030  POP_TOP | 000032  POP_TOP | 000034  POP_EXCEPT | 000036  JUMP_ABSOLUTE 74 (to 74) | 000038  RERAISE | 000040  JUMP_FORWARD 32 (to 74) | 000042  SETUP_FINALLY 10 (to 54) | 000044  LOAD_FAST 1 (release) | 000046  CALL_FUNCTION 0 | 000048  POP_TOP | 000050  POP_BLOCK | 000052  JUMP_FORWARD 18 (to 72) | 000054  DUP_TOP | 000056  LOAD_GLOBAL 0 (ValueError) | 000058  JUMP_IF_NOT_EXC_MATCH 70 (to 70) | 000060  POP_TOP | 000062  POP_TOP | 000064  POP_TOP | 000066  POP_EXCEPT | 000068  JUMP_FORWARD 2 (to 72) | 000070  RERAISE | 000072  RERAISE | 000074  LOAD_CONST 0 (None) | 000076  RETURN_VALUE | 
def return_and_handler(fetch, release):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 39; 132 code bytes
    # 000000  SETUP_FINALLY 86 (to 88) | 000002  LOAD_FAST 0 (fetch) | 000004  CALL_FUNCTION 0 | 000006  POP_BLOCK | 000008  SETUP_FINALLY 10 (to 20) | 000010  LOAD_FAST 1 (release) | 000012  CALL_FUNCTION 0 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  RETURN_VALUE | 000020  DUP_TOP | 000022  LOAD_GLOBAL 0 (Exception) | 000024  JUMP_IF_NOT_EXC_MATCH 44 (to 44) | 000026  POP_TOP | 000028  POP_TOP | 000030  POP_TOP | 000032  LOAD_FAST 1 (release) | 000034  LOAD_CONST 0 (None) | 000036  CALL_FUNCTION 1 | 000038  POP_TOP | 000040  POP_EXCEPT | 000042  RETURN_VALUE | 000044  RERAISE | 000046  RETURN_VALUE | 000048  SETUP_FINALLY 10 (to 60) | 000050  LOAD_FAST 1 (release) | 000052  CALL_FUNCTION 0 | 000054  POP_TOP | 000056  POP_BLOCK | 000058  JUMP_ABSOLUTE 128 (to 128) | 000060  DUP_TOP | 000062  LOAD_GLOBAL 0 (Exception) | 000064  JUMP_IF_NOT_EXC_MATCH 84 (to 84) | 000066  POP_TOP | 000068  POP_TOP | 000070  POP_TOP | 000072  LOAD_FAST 1 (release) | 000074  LOAD_CONST 0 (None) | 000076  CALL_FUNCTION 1 | 000078  POP_TOP | 000080  POP_EXCEPT | 000082  JUMP_ABSOLUTE 128 (to 128) | 000084  RERAISE | 000086  JUMP_FORWARD 40 (to 128) | 000088  SETUP_FINALLY 10 (to 100) | 000090  LOAD_FAST 1 (release) | 000092  CALL_FUNCTION 0 | 000094  POP_TOP | 000096  POP_BLOCK | 000098  JUMP_FORWARD 26 (to 126) | 000100  DUP_TOP | 000102  LOAD_GLOBAL 0 (Exception) | 000104  JUMP_IF_NOT_EXC_MATCH 124 (to 124) | 000106  POP_TOP | 000108  POP_TOP | 000110  POP_TOP | 000112  LOAD_FAST 1 (release) | 000114  LOAD_CONST 0 (None) | 000116  CALL_FUNCTION 1 | 000118  POP_TOP | 000120  POP_EXCEPT | 000122  JUMP_FORWARD 2 (to 126) | 000124  RERAISE | 000126  RERAISE | 000128  LOAD_CONST 0 (None) | 000130  RETURN_VALUE | 
def nested_closed(fetch, release):
    try:
        try:
            fetch()
        finally:
            release(1)
        return fetch(2)
    finally:
        release(3)
def closed_handler(fetch, release):
    try:
        try:
            fetch()
        except KeyError:
            release(0)
        return fetch(2)
    finally:
        release(3)
