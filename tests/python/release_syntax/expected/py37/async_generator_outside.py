# INCOMPLETE Python module; marked fallback bodies are not recovered source
def probe(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.7, first line 1; 14 code bytes
    # 000000  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000002  LOAD_CONST 2 (probe.<locals>.<genexpr>) | 000004  MAKE_FUNCTION 0 | 000006  LOAD_FAST 0 (items) | 000008  GET_AITER | 000010  CALL_FUNCTION 1 | 000012  RETURN_VALUE | 
    (
        # FALLBACK code-child placeholder; body and creation site unknown
        # <genexpr>
        (None for _code_2 in ())
    )
