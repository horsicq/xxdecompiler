# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K95 fixture: nested ifs that fall off the end of a function (3.10/3.11 copies).'
def add_tag(self, tag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal visits constant slot 2 before slot 1; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 6; 56 code bytes
    # 000000  LOAD_GLOBAL 0 (isinstance)
    # 000002  LOAD_FAST 1 (tag)
    # 000004  LOAD_GLOBAL 1 (str)
    # 000006  CALL_FUNCTION 2
    # 000008  POP_JUMP_IF_FALSE 20 (to 40)
    # 000010  LOAD_FAST 1 (tag)
    # 000012  LOAD_FAST 0 (self)
    # 000014  LOAD_ATTR 2 (tags)
    # 000016  CONTAINS_OP 1
    # 000018  POP_JUMP_IF_FALSE 18 (to 36)
    # 000020  LOAD_FAST 0 (self)
    # 000022  LOAD_ATTR 2 (tags)
    # 000024  LOAD_METHOD 3 (append)
    # 000026  LOAD_FAST 1 (tag)
    # 000028  CALL_METHOD 1
    # 000030  POP_TOP
    # 000032  LOAD_CONST 2 (None)
    # 000034  RETURN_VALUE
    # 000036  LOAD_CONST 2 (None)
    # 000038  RETURN_VALUE
    # 000040  LOAD_GLOBAL 4 (TypeError)
    # 000042  LOAD_CONST 1 (tag must be a string: %s)
    # 000044  LOAD_GLOBAL 5 (type)
    # 000046  LOAD_FAST 1 (tag)
    # 000048  CALL_FUNCTION 1
    # 000050  BINARY_MODULO
    # 000052  CALL_FUNCTION 1
    # 000054  RAISE_VARARGS 1
def report(self, out, example):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 15; 46 code bytes
    # 000000  LOAD_FAST 0 (self)
    # 000002  LOAD_ATTR 0 (verbose)
    # 000004  POP_JUMP_IF_FALSE 21 (to 42)
    # 000006  LOAD_FAST 2 (example)
    # 000008  LOAD_ATTR 1 (want)
    # 000010  POP_JUMP_IF_FALSE 15 (to 30)
    # 000012  LOAD_FAST 1 (out)
    # 000014  LOAD_CONST 1 (Trying:\x0a)
    # 000016  LOAD_FAST 2 (example)
    # 000018  LOAD_ATTR 2 (source)
    # 000020  BINARY_ADD
    # 000022  CALL_FUNCTION 1
    # 000024  POP_TOP
    # 000026  LOAD_CONST 3 (None)
    # 000028  RETURN_VALUE
    # 000030  LOAD_FAST 1 (out)
    # 000032  LOAD_CONST 2 (Nothing expected\x0a)
    # 000034  CALL_FUNCTION 1
    # 000036  POP_TOP
    # 000038  LOAD_CONST 3 (None)
    # 000040  RETURN_VALUE
    # 000042  LOAD_CONST 3 (None)
    # 000044  RETURN_VALUE
def explicit_tag(self, tag):
    'Near miss: an explicit return None of its own.'
    if isinstance(tag, str):
        if tag not in self.tags:
            self.tags.append(tag)
            return None
        return None
    raise TypeError('tag must be a string: %s' % type(tag))
def one_line(self, file):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # redirected terminal exit copies need the implicit-return spelling
    ...
    # CPython 3.10, first line 34; 52 code bytes
    # 000000  LOAD_FAST 0 (self)
    # 000002  LOAD_ATTR 0 (done)
    # 000004  POP_JUMP_IF_FALSE 5 (to 10)
    # 000006  LOAD_CONST 1 (None)
    # 000008  RETURN_VALUE
    # 000010  LOAD_FAST 0 (self)
    # 000012  LOAD_ATTR 1 (limit)
    # 000014  STORE_FAST 2 (limit)
    # 000016  LOAD_FAST 2 (limit)
    # 000018  POP_JUMP_IF_FALSE 22 (to 44)
    # 000020  LOAD_FAST 1 (file)
    # 000022  LOAD_METHOD 2 (tell)
    # 000024  CALL_METHOD 0
    # 000026  LOAD_FAST 2 (limit)
    # 000028  COMPARE_OP 4 (>)
    # 000030  POP_JUMP_IF_FALSE 24 (to 48)
    # 000032  LOAD_FAST 0 (self)
    # 000034  LOAD_METHOD 3 (roll)
    # 000036  CALL_METHOD 0
    # 000038  POP_TOP
    # 000040  LOAD_CONST 1 (None)
    # 000042  RETURN_VALUE
    # 000044  LOAD_CONST 1 (None)
    # 000046  RETURN_VALUE
    # 000048  LOAD_CONST 1 (None)
    # 000050  RETURN_VALUE
