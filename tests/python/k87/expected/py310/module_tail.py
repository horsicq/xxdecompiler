# INCOMPLETE Python module; fallback output is not recovered source
# <module>
# legacy bare-handler loop boundary is not proven
...
# CPython 3.10, first line 1; 54 code bytes
# 000000  LOAD_CONST 0 (K87: module code that ends with a loop and a trailing pass (the shared\x0amodule exit keeps its own line). Compile only.)
# 000002  STORE_NAME 0 (__doc__)
# 000004  BUILD_LIST 0
# 000006  STORE_NAME 1 (pending)
# 000008  LOAD_NAME 1 (pending)
# 000010  POP_JUMP_IF_FALSE 25 (to 50)
# 000012  SETUP_FINALLY 10 (to 34)
# 000014  LOAD_NAME 1 (pending)
# 000016  LOAD_CONST 1 (0)
# 000018  BINARY_SUBSCR
# 000020  POP_JUMP_IF_FALSE 15 (to 30)
# 000022  LOAD_NAME 1 (pending)
# 000024  LOAD_METHOD 2 (pop)
# 000026  CALL_METHOD 0
# 000028  STORE_NAME 3 (state)
# 000030  POP_BLOCK
# 000032  JUMP_FORWARD 6 (to 46)
# 000034  POP_TOP
# 000036  POP_TOP
# 000038  POP_TOP
# 000040  LOAD_CONST 2 (None)
# 000042  STORE_NAME 3 (state)
# 000044  POP_EXCEPT
# 000046  LOAD_NAME 1 (pending)
# 000048  POP_JUMP_IF_TRUE 6 (to 12)
# 000050  LOAD_CONST 2 (None)
# 000052  RETURN_VALUE
