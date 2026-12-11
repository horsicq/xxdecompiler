# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K95 fixture: if/else spellings of cloned function exits on 3.10-3.13.'
def set_mode(self, mode):
    'Set the mode to \'read\' or \'write\'.'
    if mode == 'read' or mode == 'write':
        self._mode = mode
    else:
        raise ValueError('mode must be \'read\' or \'write\': %s' % mode)
def store(self, key, value):
    'Remember a value.'
    if key in self.cache:
        self.cache[key] = value
    else:
        raise KeyError('unknown key: %r' % key)
def lookup_legacy(wide, members):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # source traversal visits constant slot 4 before slot 3; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 22; 66 code bytes
    # 000000  LOAD_FAST 0 (wide)
    # 000002  LOAD_CONST 1 (64)
    # 000004  COMPARE_OP 2 (==)
    # 000006  POP_JUMP_IF_FALSE 15 (to 30)
    # 000008  LOAD_GLOBAL 0 (first_match)
    # 000010  LOAD_CONST 2 (wide)
    # 000012  LOAD_FAST 1 (members)
    # 000014  CALL_FUNCTION 2
    # 000016  STORE_FAST 2 (member)
    # 000018  LOAD_FAST 2 (member)
    # 000020  POP_JUMP_IF_FALSE 13 (to 26)
    # 000022  LOAD_FAST 2 (member)
    # 000024  RETURN_VALUE
    # 000026  LOAD_CONST 4 (None)
    # 000028  RETURN_VALUE
    # 000030  LOAD_CONST 3 (<marshal kind 14, count 2>)
    # 000032  GET_ITER
    # 000034  FOR_ITER 13 (to 62)
    # 000036  STORE_FAST 3 (name)
    # 000038  LOAD_GLOBAL 0 (first_match)
    # 000040  LOAD_FAST 3 (name)
    # 000042  LOAD_FAST 1 (members)
    # 000044  CALL_FUNCTION 2
    # 000046  STORE_FAST 2 (member)
    # 000048  LOAD_FAST 2 (member)
    # 000050  POP_JUMP_IF_FALSE 30 (to 60)
    # 000052  LOAD_FAST 2 (member)
    # 000054  ROT_TWO
    # 000056  POP_TOP
    # 000058  RETURN_VALUE
    # 000060  JUMP_ABSOLUTE 17 (to 34)
    # 000062  LOAD_CONST 4 (None)
    # 000064  RETURN_VALUE
def binding(node, name, package=None):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 36; 86 code bytes
    # 000000  LOAD_FAST 0 (node)
    # 000002  LOAD_ATTR 0 (kind)
    # 000004  LOAD_CONST 1 (1)
    # 000006  COMPARE_OP 2 (==)
    # 000008  POP_JUMP_IF_FALSE 16 (to 32)
    # 000010  LOAD_FAST 2 (package)
    # 000012  POP_JUMP_IF_TRUE 16 (to 32)
    # 000014  LOAD_FAST 0 (node)
    # 000016  LOAD_ATTR 1 (value)
    # 000018  LOAD_FAST 1 (name)
    # 000020  COMPARE_OP 2 (==)
    # 000022  POP_JUMP_IF_FALSE 14 (to 28)
    # 000024  LOAD_FAST 0 (node)
    # 000026  RETURN_VALUE
    # 000028  LOAD_CONST 3 (None)
    # 000030  RETURN_VALUE
    # 000032  LOAD_FAST 0 (node)
    # 000034  LOAD_ATTR 0 (kind)
    # 000036  LOAD_CONST 2 (2)
    # 000038  COMPARE_OP 2 (==)
    # 000040  POP_JUMP_IF_FALSE 41 (to 82)
    # 000042  LOAD_FAST 2 (package)
    # 000044  POP_JUMP_IF_FALSE 34 (to 68)
    # 000046  LOAD_GLOBAL 2 (str)
    # 000048  LOAD_FAST 0 (node)
    # 000050  LOAD_ATTR 3 (first)
    # 000052  CALL_FUNCTION 1
    # 000054  LOAD_METHOD 4 (strip)
    # 000056  CALL_METHOD 0
    # 000058  LOAD_FAST 2 (package)
    # 000060  COMPARE_OP 3 (!=)
    # 000062  POP_JUMP_IF_FALSE 34 (to 68)
    # 000064  LOAD_CONST 3 (None)
    # 000066  RETURN_VALUE
    # 000068  LOAD_FAST 0 (node)
    # 000070  LOAD_ATTR 1 (value)
    # 000072  LOAD_FAST 1 (name)
    # 000074  COMPARE_OP 2 (==)
    # 000076  POP_JUMP_IF_FALSE 41 (to 82)
    # 000078  LOAD_FAST 0 (node)
    # 000080  RETURN_VALUE
    # 000082  LOAD_CONST 3 (None)
    # 000084  RETURN_VALUE
def control_two_values(self, key):
    'Control: two different return values keep both returns.'
    if key in self.closed:
        self.log(key)
        return 'closed'
    self.queue(key)
    return 'queued'
