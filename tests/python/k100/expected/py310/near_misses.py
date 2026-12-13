# INCOMPLETE Python module; marked fallback bodies are not recovered source
def while_scan(items, known):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 6; 64 code bytes
    # 000000  SETUP_FINALLY 21 (to 44)
    # 000002  LOAD_FAST 0 (items)
    # 000004  POP_JUMP_IF_FALSE 19 (to 38)
    # 000006  LOAD_FAST 0 (items)
    # 000008  LOAD_METHOD 0 (pop)
    # 000010  CALL_METHOD 0
    # 000012  STORE_FAST 2 (item)
    # 000014  LOAD_FAST 2 (item)
    # 000016  LOAD_FAST 1 (known)
    # 000018  CONTAINS_OP 0
    # 000020  POP_JUMP_IF_FALSE 14 (to 28)
    # 000022  LOAD_FAST 2 (item)
    # 000024  POP_BLOCK
    # 000026  RETURN_VALUE
    # 000028  LOAD_FAST 0 (items)
    # 000030  POP_JUMP_IF_TRUE 3 (to 6)
    # 000032  POP_BLOCK
    # 000034  LOAD_CONST 0 (None)
    # 000036  RETURN_VALUE
    # 000038  POP_BLOCK
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  DUP_TOP
    # 000046  LOAD_GLOBAL 1 (KeyError)
    # 000048  JUMP_IF_NOT_EXC_MATCH 31 (to 62)
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  POP_EXCEPT
    # 000058  LOAD_CONST 0 (None)
    # 000060  RETURN_VALUE
    # 000062  RERAISE 0
async def async_scan(items, known):
    try:
        async for item in items:
            if item in known:
                return item
    except KeyError:
        pass
    return None
def nested_break(groups, known):
    try:
        for group in groups:
            for item in group:
                if item in known:
                    break
    except KeyError:
        pass
    return None
