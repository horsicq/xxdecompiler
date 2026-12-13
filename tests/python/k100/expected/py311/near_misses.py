# INCOMPLETE Python module; marked fallback bodies are not recovered source
def while_scan(items, known):
    try:
        while items:
            item = items.pop()
            if item in known:
                return item
    except KeyError:
        pass
    return None
async def async_scan(items, known):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.11, first line 17; 84 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  NOP
    # 000008  LOAD_FAST 0 (items)
    # 000010  GET_AITER
    # 000012  GET_ANEXT
    # 000014  LOAD_CONST 0 (None)
    # 000016  SEND 3 (to 24)
    # 000018  YIELD_VALUE
    # 000020  RESUME 3
    # 000022  JUMP_BACKWARD_NO_INTERRUPT 4 (to 16)
    # 000024  STORE_FAST 2 (item)
    # 000026  LOAD_FAST 2 (item)
    # 000028  LOAD_FAST 1 (known)
    # 000030  CONTAINS_OP 0
    # 000032  POP_JUMP_FORWARD_IF_FALSE 4 (to 42)
    # 000034  LOAD_FAST 2 (item)
    # 000036  SWAP 2
    # 000038  POP_TOP
    # 000040  RETURN_VALUE
    # 000042  JUMP_BACKWARD 16 (to 12)
    # 000044  END_ASYNC_FOR
    # 000046  JUMP_FORWARD 16 (to 80)
    # 000048  PUSH_EXC_INFO
    # 000050  LOAD_GLOBAL 0 (KeyError)
    # 000062  CHECK_EXC_MATCH
    # 000064  POP_JUMP_FORWARD_IF_FALSE 3 (to 72)
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  JUMP_FORWARD 4 (to 80)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 84 02 18 00 86 06 16 02 8c 08 18 00 95 02 18 00
    # exception bytes +16: 98 0a 25 03 a4 01 25 03
def nested_break(groups, known):
    try:
        for group in groups:
            for item in group:
                if item in known:
                    break
    except KeyError:
        pass
