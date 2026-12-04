# INCOMPLETE Python module; marked fallback bodies are not recovered source
class Rollback:
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source constant/expression/signature is not faithfully representable
    ...
    # CPython 3.10, first line 3; 30 code bytes
    # 000000  LOAD_NAME 0 (__name__)
    # 000002  STORE_NAME 1 (__module__)
    # 000004  LOAD_CONST 0 (Rollback)
    # 000006  STORE_NAME 2 (__qualname__)
    # 000008  LOAD_BUILD_CLASS
    # 000010  LOAD_CONST 1 (<marshal kind 19, count 0>)
    # 000012  LOAD_CONST 2 (Surviving)
    # 000014  MAKE_FUNCTION 0
    # 000016  LOAD_CONST 2 (Surviving)
    # 000018  CALL_FUNCTION 2
    # 000020  STORE_NAME 3 (Surviving)
    # 000022  LOAD_CONST 3 (-0)
    # 000024  STORE_NAME 4 (unavailable)
    # 000026  LOAD_CONST 4 (None)
    # 000028  RETURN_VALUE
    # detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
    class Surviving:
        value = 179
