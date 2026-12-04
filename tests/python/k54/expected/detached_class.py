# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 42 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 6 (<marshal kind 7, count 5>)
# 000004  STORE_NAME 0 (RETAINED)
# 000006  LOAD_BUILD_CLASS
# 000008  PUSH_NULL
# 000010  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000012  MAKE_FUNCTION
# 000014  LOAD_CONST 2 (Record)
# 000016  CALL 2
# 000024  STORE_NAME 1 (Record)
# 000026  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000028  MAKE_FUNCTION
# 000030  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000032  MAKE_FUNCTION
# 000034  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000036  STORE_NAME 2 (after)
# 000038  LOAD_CONST 5 (None)
# 000040  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Record:
    value: int
    name: str = 'sample'
    def read(self, default: int=0) -> int:
        return self.value
# detached annotation signature recovered; defaults and decorators unknown
def after(value: bytes) -> bytes:
    return value
