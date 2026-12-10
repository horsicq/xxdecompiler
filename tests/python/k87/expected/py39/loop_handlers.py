# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: try statements with a bare handler as the body of while and for\x0aloops, and a for loop whose try suite breaks from an else arm. Compile only.'
def poll(queue, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.9, first line 7; 48 code bytes
    # 000000  SETUP_FINALLY 18 (to 20) | 000002  LOAD_FAST 1 (log) | 000004  LOAD_METHOD 0 (append) | 000006  LOAD_FAST 0 (queue) | 000008  LOAD_METHOD 1 (get) | 000010  CALL_METHOD 0 | 000012  CALL_METHOD 1 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  JUMP_ABSOLUTE 0 (to 0) | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_TOP | 000026  LOAD_FAST 1 (log) | 000028  LOAD_METHOD 0 (append) | 000030  LOAD_CONST 0 (None) | 000032  CALL_METHOD 1 | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  JUMP_ABSOLUTE 0 (to 0) | 000040  RERAISE | 000042  JUMP_ABSOLUTE 0 (to 0) | 000044  LOAD_CONST 0 (None) | 000046  RETURN_VALUE | 
def poll_until(queue, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.9, first line 15; 70 code bytes
    # 000000  LOAD_FAST 0 (queue) | 000002  LOAD_ATTR 0 (alive) | 000004  POP_JUMP_IF_FALSE 56 (to 56) | 000006  SETUP_FINALLY 24 (to 32) | 000008  LOAD_FAST 0 (queue) | 000010  LOAD_ATTR 1 (ready) | 000012  POP_JUMP_IF_FALSE 28 (to 28) | 000014  LOAD_FAST 1 (log) | 000016  LOAD_METHOD 2 (append) | 000018  LOAD_FAST 0 (queue) | 000020  LOAD_METHOD 3 (get) | 000022  CALL_METHOD 0 | 000024  CALL_METHOD 1 | 000026  POP_TOP | 000028  POP_BLOCK | 000030  JUMP_ABSOLUTE 0 (to 0) | 000032  POP_TOP | 000034  POP_TOP | 000036  POP_TOP | 000038  LOAD_FAST 1 (log) | 000040  LOAD_METHOD 2 (append) | 000042  LOAD_CONST 0 (None) | 000044  CALL_METHOD 1 | 000046  POP_TOP | 000048  POP_EXCEPT | 000050  JUMP_ABSOLUTE 0 (to 0) | 000052  RERAISE | 000054  JUMP_ABSOLUTE 0 (to 0) | 000056  LOAD_FAST 1 (log) | 000058  LOAD_METHOD 2 (append) | 000060  LOAD_FAST 0 (queue) | 000062  CALL_METHOD 1 | 000064  POP_TOP | 000066  LOAD_CONST 0 (None) | 000068  RETURN_VALUE | 
def poll_forever(queue, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # unreachable compiler block requires scope/exit provenance
    ...
    # CPython 3.9, first line 25; 58 code bytes
    # 000000  SETUP_FINALLY 18 (to 20) | 000002  LOAD_FAST 1 (log) | 000004  LOAD_METHOD 0 (append) | 000006  LOAD_FAST 0 (queue) | 000008  LOAD_METHOD 1 (get) | 000010  CALL_METHOD 0 | 000012  CALL_METHOD 1 | 000014  POP_TOP | 000016  POP_BLOCK | 000018  JUMP_ABSOLUTE 0 (to 0) | 000020  POP_TOP | 000022  POP_TOP | 000024  POP_TOP | 000026  LOAD_FAST 1 (log) | 000028  LOAD_METHOD 0 (append) | 000030  LOAD_CONST 0 (None) | 000032  CALL_METHOD 1 | 000034  POP_TOP | 000036  POP_EXCEPT | 000038  JUMP_ABSOLUTE 0 (to 0) | 000040  RERAISE | 000042  JUMP_ABSOLUTE 0 (to 0) | 000044  LOAD_FAST 1 (log) | 000046  LOAD_METHOD 0 (append) | 000048  LOAD_FAST 0 (queue) | 000050  CALL_METHOD 1 | 000052  POP_TOP | 000054  LOAD_CONST 0 (None) | 000056  RETURN_VALUE | 
def scan(items, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.9, first line 34; 76 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 56 (to 62) | 000006  STORE_FAST 2 (item) | 000008  SETUP_FINALLY 28 (to 38) | 000010  LOAD_FAST 2 (item) | 000012  LOAD_ATTR 0 (valid) | 000014  POP_JUMP_IF_FALSE 28 (to 28) | 000016  LOAD_FAST 1 (log) | 000018  LOAD_METHOD 1 (append) | 000020  LOAD_FAST 2 (item) | 000022  CALL_METHOD 1 | 000024  POP_TOP | 000026  JUMP_FORWARD 6 (to 34) | 000028  POP_BLOCK | 000030  POP_TOP | 000032  JUMP_ABSOLUTE 62 (to 62) | 000034  POP_BLOCK | 000036  JUMP_ABSOLUTE 4 (to 4) | 000038  POP_TOP | 000040  POP_TOP | 000042  POP_TOP | 000044  LOAD_FAST 1 (log) | 000046  LOAD_METHOD 1 (append) | 000048  LOAD_CONST 0 (None) | 000050  CALL_METHOD 1 | 000052  POP_TOP | 000054  POP_EXCEPT | 000056  JUMP_ABSOLUTE 4 (to 4) | 000058  RERAISE | 000060  JUMP_ABSOLUTE 4 (to 4) | 000062  LOAD_FAST 1 (log) | 000064  LOAD_METHOD 1 (append) | 000066  LOAD_FAST 0 (items) | 000068  CALL_METHOD 1 | 000070  POP_TOP | 000072  LOAD_CONST 0 (None) | 000074  RETURN_VALUE | 
def scan_named(items, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.9, first line 46; 78 code bytes
    # 000000  LOAD_FAST 0 (items) | 000002  GET_ITER | 000004  FOR_ITER 68 (to 74) | 000006  STORE_FAST 2 (item) | 000008  SETUP_FINALLY 40 (to 50) | 000010  LOAD_FAST 2 (item) | 000012  LOAD_ATTR 0 (valid) | 000014  POP_JUMP_IF_FALSE 40 (to 40) | 000016  LOAD_FAST 1 (log) | 000018  LOAD_METHOD 1 (append) | 000020  LOAD_FAST 2 (item) | 000022  LOAD_ATTR 2 (name) | 000024  CALL_METHOD 1 | 000026  POP_TOP | 000028  LOAD_FAST 1 (log) | 000030  LOAD_METHOD 1 (append) | 000032  LOAD_FAST 2 (item) | 000034  CALL_METHOD 1 | 000036  POP_TOP | 000038  JUMP_FORWARD 6 (to 46) | 000040  POP_BLOCK | 000042  POP_TOP | 000044  JUMP_ABSOLUTE 74 (to 74) | 000046  POP_BLOCK | 000048  JUMP_ABSOLUTE 4 (to 4) | 000050  POP_TOP | 000052  POP_TOP | 000054  POP_TOP | 000056  LOAD_FAST 1 (log) | 000058  LOAD_METHOD 1 (append) | 000060  LOAD_CONST 0 (None) | 000062  CALL_METHOD 1 | 000064  POP_TOP | 000066  POP_EXCEPT | 000068  JUMP_ABSOLUTE 4 (to 4) | 000070  RERAISE | 000072  JUMP_ABSOLUTE 4 (to 4) | 000074  LOAD_FAST 1 (log) | 000076  RETURN_VALUE | 
def retry(ready, attempt):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.9, first line 59; 40 code bytes
    # 000000  LOAD_FAST 0 (ready) | 000002  POP_JUMP_IF_FALSE 36 (to 36) | 000004  SETUP_FINALLY 12 (to 18) | 000006  LOAD_FAST 1 (attempt) | 000008  LOAD_CONST 1 (3) | 000010  CALL_FUNCTION 1 | 000012  STORE_FAST 0 (ready) | 000014  POP_BLOCK | 000016  JUMP_ABSOLUTE 0 (to 0) | 000018  POP_TOP | 000020  POP_TOP | 000022  POP_TOP | 000024  LOAD_CONST 2 (False) | 000026  STORE_FAST 0 (ready) | 000028  POP_EXCEPT | 000030  JUMP_ABSOLUTE 0 (to 0) | 000032  RERAISE | 000034  JUMP_ABSOLUTE 0 (to 0) | 000036  LOAD_CONST 3 (9) | 000038  RETURN_VALUE | 
