# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def probe(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # child definition cannot be represented faithfully
    ...
    # CPython 3.8, first line 1; 20 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (probe.<locals>.<listcomp>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_AITER | 000010  CALL_FUNCTION 1 | 000012  GET_AWAITABLE | 000014  LOAD_CONST 0 (None) | 000016  YIELD_FROM | 000018  RETURN_VALUE | 
    (
        # FALLBACK code-child placeholder; body and creation site unknown
        # <listcomp>
        [None for _code_2 in ()]
    )
