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
    # CPython 3.13, first line 22; 124 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (wide)
    # 000004  LOAD_CONST 1 (64)
    # 000006  COMPARE_OP 88 (bool(==))
    # 000010  POP_JUMP_IF_FALSE 23 (to 60)
    # 000014  LOAD_GLOBAL 1 (first_match + NULL)
    # 000024  LOAD_CONST 2 (wide)
    # 000026  LOAD_FAST 1 (members)
    # 000028  CALL 2
    # 000036  STORE_FAST 2 (member)
    # 000038  LOAD_FAST 2 (member)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_FALSE 2 (to 56)
    # 000052  LOAD_FAST 2 (member)
    # 000054  RETURN_VALUE
    # 000056  NOP
    # 000058  RETURN_CONST 4 (None)
    # 000060  LOAD_CONST 3 (<marshal kind 14, count 2>)
    # 000062  GET_ITER
    # 000064  FOR_ITER 25 (to 118)
    # 000068  STORE_FAST 3 (name)
    # 000070  LOAD_GLOBAL 1 (first_match + NULL)
    # 000080  LOAD_FAST_LOAD_FAST 49 (name, members)
    # 000082  CALL 2
    # 000090  STORE_FAST 2 (member)
    # 000092  LOAD_FAST 2 (member)
    # 000094  TO_BOOL
    # 000102  POP_JUMP_IF_TRUE 2 (to 110)
    # 000106  JUMP_BACKWARD 23 (to 64)
    # 000110  LOAD_FAST 2 (member)
    # 000112  SWAP 2
    # 000114  POP_TOP
    # 000116  RETURN_VALUE
    # 000118  END_FOR
    # 000120  POP_TOP
    # 000122  RETURN_CONST 4 (None)
def binding(node, name, package=None):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.13, first line 36; 252 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (node)
    # 000004  LOAD_ATTR 0 (kind)
    # 000024  LOAD_CONST 1 (1)
    # 000026  COMPARE_OP 88 (bool(==))
    # 000030  POP_JUMP_IF_FALSE 27 (to 88)
    # 000034  LOAD_FAST 2 (package)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_TRUE 20 (to 88)
    # 000048  LOAD_FAST 0 (node)
    # 000050  LOAD_ATTR 2 (value)
    # 000070  LOAD_FAST 1 (name)
    # 000072  COMPARE_OP 88 (bool(==))
    # 000076  POP_JUMP_IF_FALSE 2 (to 84)
    # 000080  LOAD_FAST 0 (node)
    # 000082  RETURN_VALUE
    # 000084  NOP
    # 000086  RETURN_CONST 3 (None)
    # 000088  LOAD_FAST 0 (node)
    # 000090  LOAD_ATTR 0 (kind)
    # 000110  LOAD_CONST 2 (2)
    # 000112  COMPARE_OP 88 (bool(==))
    # 000116  POP_JUMP_IF_FALSE 65 (to 250)
    # 000120  LOAD_FAST 2 (package)
    # 000122  TO_BOOL
    # 000130  POP_JUMP_IF_FALSE 40 (to 214)
    # 000134  LOAD_GLOBAL 5 (str + NULL)
    # 000144  LOAD_FAST 0 (node)
    # 000146  LOAD_ATTR 6 (first)
    # 000166  CALL 1
    # 000174  LOAD_ATTR 9 (strip + NULL|self)
    # 000194  CALL 0
    # 000202  LOAD_FAST 2 (package)
    # 000204  COMPARE_OP 119 (bool(!=))
    # 000208  POP_JUMP_IF_FALSE 1 (to 214)
    # 000212  RETURN_CONST 3 (None)
    # 000214  LOAD_FAST 0 (node)
    # 000216  LOAD_ATTR 2 (value)
    # 000236  LOAD_FAST 1 (name)
    # 000238  COMPARE_OP 88 (bool(==))
    # 000242  POP_JUMP_IF_FALSE 2 (to 250)
    # 000246  LOAD_FAST 0 (node)
    # 000248  RETURN_VALUE
    # 000250  RETURN_CONST 3 (None)
def control_two_values(self, key):
    'Control: two different return values keep both returns.'
    if key in self.closed:
        self.log(key)
        return 'closed'
    self.queue(key)
    return 'queued'
