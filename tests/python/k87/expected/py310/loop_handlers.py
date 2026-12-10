# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K87: try statements with a bare handler as the body of while and for\x0aloops, and a for loop whose try suite breaks from an else arm. Compile only.'
def poll(queue, log):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 7; 42 code bytes
    # 000000  NOP
    # 000002  SETUP_FINALLY 9 (to 22)
    # 000004  LOAD_FAST 1 (log)
    # 000006  LOAD_METHOD 0 (append)
    # 000008  LOAD_FAST 0 (queue)
    # 000010  LOAD_METHOD 1 (get)
    # 000012  CALL_METHOD 0
    # 000014  CALL_METHOD 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  JUMP_FORWARD 9 (to 40)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (log)
    # 000030  LOAD_METHOD 0 (append)
    # 000032  LOAD_CONST 0 (None)
    # 000034  CALL_METHOD 1
    # 000036  POP_TOP
    # 000038  POP_EXCEPT
    # 000040  JUMP_ABSOLUTE 1 (to 2)
def poll_until(queue, log):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 15; 70 code bytes
    # 000000  LOAD_FAST 0 (queue)
    # 000002  LOAD_ATTR 0 (alive)
    # 000004  POP_JUMP_IF_FALSE 28 (to 56)
    # 000006  SETUP_FINALLY 12 (to 32)
    # 000008  LOAD_FAST 0 (queue)
    # 000010  LOAD_ATTR 1 (ready)
    # 000012  POP_JUMP_IF_FALSE 14 (to 28)
    # 000014  LOAD_FAST 1 (log)
    # 000016  LOAD_METHOD 2 (append)
    # 000018  LOAD_FAST 0 (queue)
    # 000020  LOAD_METHOD 3 (get)
    # 000022  CALL_METHOD 0
    # 000024  CALL_METHOD 1
    # 000026  POP_TOP
    # 000028  POP_BLOCK
    # 000030  JUMP_FORWARD 9 (to 50)
    # 000032  POP_TOP
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  LOAD_FAST 1 (log)
    # 000040  LOAD_METHOD 2 (append)
    # 000042  LOAD_CONST 0 (None)
    # 000044  CALL_METHOD 1
    # 000046  POP_TOP
    # 000048  POP_EXCEPT
    # 000050  LOAD_FAST 0 (queue)
    # 000052  LOAD_ATTR 0 (alive)
    # 000054  POP_JUMP_IF_TRUE 3 (to 6)
    # 000056  LOAD_FAST 1 (log)
    # 000058  LOAD_METHOD 2 (append)
    # 000060  LOAD_FAST 0 (queue)
    # 000062  CALL_METHOD 1
    # 000064  POP_TOP
    # 000066  LOAD_CONST 0 (None)
    # 000068  RETURN_VALUE
def poll_forever(queue, log):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 25; 42 code bytes
    # 000000  NOP
    # 000002  SETUP_FINALLY 9 (to 22)
    # 000004  LOAD_FAST 1 (log)
    # 000006  LOAD_METHOD 0 (append)
    # 000008  LOAD_FAST 0 (queue)
    # 000010  LOAD_METHOD 1 (get)
    # 000012  CALL_METHOD 0
    # 000014  CALL_METHOD 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  JUMP_FORWARD 9 (to 40)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (log)
    # 000030  LOAD_METHOD 0 (append)
    # 000032  LOAD_CONST 0 (None)
    # 000034  CALL_METHOD 1
    # 000036  POP_TOP
    # 000038  POP_EXCEPT
    # 000040  JUMP_ABSOLUTE 1 (to 2)
def scan(items, log):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 34; 72 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 26 (to 58)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 14 (to 38)
    # 000010  LOAD_FAST 2 (item)
    # 000012  LOAD_ATTR 0 (valid)
    # 000014  POP_JUMP_IF_FALSE 14 (to 28)
    # 000016  LOAD_FAST 1 (log)
    # 000018  LOAD_METHOD 1 (append)
    # 000020  LOAD_FAST 2 (item)
    # 000022  CALL_METHOD 1
    # 000024  POP_TOP
    # 000026  JUMP_FORWARD 3 (to 34)
    # 000028  POP_BLOCK
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 12 (to 58)
    # 000034  POP_BLOCK
    # 000036  JUMP_ABSOLUTE 2 (to 4)
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  LOAD_FAST 1 (log)
    # 000046  LOAD_METHOD 1 (append)
    # 000048  LOAD_CONST 0 (None)
    # 000050  CALL_METHOD 1
    # 000052  POP_TOP
    # 000054  POP_EXCEPT
    # 000056  JUMP_ABSOLUTE 2 (to 4)
    # 000058  LOAD_FAST 1 (log)
    # 000060  LOAD_METHOD 1 (append)
    # 000062  LOAD_FAST 0 (items)
    # 000064  CALL_METHOD 1
    # 000066  POP_TOP
    # 000068  LOAD_CONST 0 (None)
    # 000070  RETURN_VALUE
def scan_named(items, log):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 46; 76 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 33 (to 72)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 21 (to 52)
    # 000010  LOAD_FAST 2 (item)
    # 000012  LOAD_ATTR 0 (valid)
    # 000014  POP_JUMP_IF_FALSE 20 (to 40)
    # 000016  LOAD_FAST 1 (log)
    # 000018  LOAD_METHOD 1 (append)
    # 000020  LOAD_FAST 2 (item)
    # 000022  LOAD_ATTR 2 (name)
    # 000024  CALL_METHOD 1
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (log)
    # 000030  LOAD_METHOD 1 (append)
    # 000032  LOAD_FAST 2 (item)
    # 000034  CALL_METHOD 1
    # 000036  POP_TOP
    # 000038  JUMP_FORWARD 4 (to 48)
    # 000040  POP_BLOCK
    # 000042  POP_TOP
    # 000044  LOAD_FAST 1 (log)
    # 000046  RETURN_VALUE
    # 000048  POP_BLOCK
    # 000050  JUMP_ABSOLUTE 2 (to 4)
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  POP_TOP
    # 000058  LOAD_FAST 1 (log)
    # 000060  LOAD_METHOD 1 (append)
    # 000062  LOAD_CONST 0 (None)
    # 000064  CALL_METHOD 1
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  JUMP_ABSOLUTE 2 (to 4)
    # 000072  LOAD_FAST 1 (log)
    # 000074  RETURN_VALUE
def retry(ready, attempt):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 59; 38 code bytes
    # 000000  LOAD_FAST 0 (ready)
    # 000002  POP_JUMP_IF_FALSE 17 (to 34)
    # 000004  SETUP_FINALLY 6 (to 18)
    # 000006  LOAD_FAST 1 (attempt)
    # 000008  LOAD_CONST 1 (3)
    # 000010  CALL_FUNCTION 1
    # 000012  STORE_FAST 0 (ready)
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 6 (to 30)
    # 000018  POP_TOP
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  LOAD_CONST 2 (False)
    # 000026  STORE_FAST 0 (ready)
    # 000028  POP_EXCEPT
    # 000030  LOAD_FAST 0 (ready)
    # 000032  POP_JUMP_IF_TRUE 2 (to 4)
    # 000034  LOAD_CONST 3 (9)
    # 000036  RETURN_VALUE
