# INCOMPLETE Python module; marked fallback bodies are not recovered source
class Local:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy sibling generator expressions require compiler line-identity preservation
    ...
    # CPython 3.9, first line 3; 48 code bytes
    # 000000  LOAD_NAME 0 (__name__) | 000002  STORE_NAME 1 (__module__) | 000004  LOAD_CONST 0 (Local) | 000006  STORE_NAME 2 (__qualname__) | 000008  LOAD_NAME 3 (sum) | 000010  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000012  LOAD_CONST 2 (Local.<genexpr>) | 000014  MAKE_FUNCTION 0 | 000016  LOAD_NAME 4 (first) | 000018  GET_ITER | 000020  CALL_FUNCTION 1 | 000022  CALL_FUNCTION 1 | 000024  LOAD_NAME 3 (sum) | 000026  LOAD_CONST 1 (<marshal kind 19, count 0>) | 000028  LOAD_CONST 2 (Local.<genexpr>) | 000030  MAKE_FUNCTION 0 | 000032  LOAD_NAME 5 (second) | 000034  GET_ITER | 000036  CALL_FUNCTION 1 | 000038  CALL_FUNCTION 1 | 000040  BINARY_ADD | 000042  STORE_NAME 6 (total) | 000044  LOAD_CONST 3 (None) | 000046  RETURN_VALUE | 
    (
        # FALLBACK code-child placeholder; body and creation site unknown
        # <genexpr>
        (None for _code_2 in ())
    )
def following(value):
    return value + 19
