# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose_branch(parcel, alternate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # 3.14 empty handler before else and continuation has unproven cloned-exit line layout
    ...
    # CPython 3.14, first line 3; 132 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW 0 (parcel)
    # 000006  LOAD_ATTR 0 (action)
    # 000026  STORE_FAST 2 (action)
    # 000028  LOAD_FAST_BORROW 1 (alternate)
    # 000030  TO_BOOL
    # 000038  POP_JUMP_IF_FALSE 9 (to 60)
    # 000042  NOT_TAKEN
    # 000044  LOAD_FAST_BORROW 2 (action)
    # 000046  PUSH_NULL
    # 000048  LOAD_FAST_BORROW 1 (alternate)
    # 000050  CALL 1
    # 000058  RETURN_VALUE
    # 000060  LOAD_FAST_BORROW 2 (action)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 0 (parcel)
    # 000066  CALL 1
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 2 (AttributeError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 15 (to 124)
    # 000094  NOT_TAKEN
    # 000096  POP_TOP
    # 000098  POP_EXCEPT
    # 000100  LOAD_FAST 0 (parcel)
    # 000102  LOAD_ATTR 4 (default)
    # 000122  RETURN_VALUE
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 0c 26 00 a6 0b 3f 03 be 01 3f 03
