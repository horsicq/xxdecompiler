# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def probe(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # opcode protocol not implemented in P3 recovery
    ...
    # CPython 3.6, first line 1; 24 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (probe.<locals>.<listcomp>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_AITER | 000010  LOAD_CONST 0 (None) | 000012  YIELD_FROM | 000014  CALL_FUNCTION 1 | 000016  GET_AWAITABLE | 000018  LOAD_CONST 0 (None) | 000020  YIELD_FROM | 000022  RETURN_VALUE | 
    (
        # FALLBACK code-child placeholder; body and creation site unknown
        # <listcomp>
        [None for _code_2 in ()]
    )
