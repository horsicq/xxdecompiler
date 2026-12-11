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
    # CPython 3.12, first line 22; 98 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (wide)
    # 000004  LOAD_CONST 1 (64)
    # 000006  COMPARE_OP 40 (==)
    # 000010  POP_JUMP_IF_FALSE 17 (to 46)
    # 000012  LOAD_GLOBAL 1 (NULL + first_match)
    # 000022  LOAD_CONST 2 (wide)
    # 000024  LOAD_FAST 1 (members)
    # 000026  CALL 2
    # 000034  STORE_FAST 2 (member)
    # 000036  LOAD_FAST 2 (member)
    # 000038  POP_JUMP_IF_FALSE 2 (to 44)
    # 000040  LOAD_FAST 2 (member)
    # 000042  RETURN_VALUE
    # 000044  RETURN_CONST 4 (None)
    # 000046  LOAD_CONST 3 (<marshal kind 14, count 2>)
    # 000048  GET_ITER
    # 000050  FOR_ITER 20 (to 94)
    # 000054  STORE_FAST 3 (name)
    # 000056  LOAD_GLOBAL 1 (NULL + first_match)
    # 000066  LOAD_FAST 3 (name)
    # 000068  LOAD_FAST 1 (members)
    # 000070  CALL 2
    # 000078  STORE_FAST 2 (member)
    # 000080  LOAD_FAST 2 (member)
    # 000082  POP_JUMP_IF_TRUE 1 (to 86)
    # 000084  JUMP_BACKWARD 18 (to 50)
    # 000086  LOAD_FAST 2 (member)
    # 000088  SWAP 2
    # 000090  POP_TOP
    # 000092  RETURN_VALUE
    # 000094  END_FOR
    # 000096  RETURN_CONST 4 (None)
def binding(node, name, package=None):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.12, first line 36; 220 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (node)
    # 000004  LOAD_ATTR 0 (kind)
    # 000024  LOAD_CONST 1 (1)
    # 000026  COMPARE_OP 40 (==)
    # 000030  POP_JUMP_IF_FALSE 20 (to 72)
    # 000032  LOAD_FAST 2 (package)
    # 000034  POP_JUMP_IF_TRUE 18 (to 72)
    # 000036  LOAD_FAST 0 (node)
    # 000038  LOAD_ATTR 2 (value)
    # 000058  LOAD_FAST 1 (name)
    # 000060  COMPARE_OP 40 (==)
    # 000064  POP_JUMP_IF_FALSE 2 (to 70)
    # 000066  LOAD_FAST 0 (node)
    # 000068  RETURN_VALUE
    # 000070  RETURN_CONST 3 (None)
    # 000072  LOAD_FAST 0 (node)
    # 000074  LOAD_ATTR 0 (kind)
    # 000094  LOAD_CONST 2 (2)
    # 000096  COMPARE_OP 40 (==)
    # 000100  POP_JUMP_IF_FALSE 58 (to 218)
    # 000102  LOAD_FAST 2 (package)
    # 000104  POP_JUMP_IF_FALSE 39 (to 184)
    # 000106  LOAD_GLOBAL 5 (NULL + str)
    # 000116  LOAD_FAST 0 (node)
    # 000118  LOAD_ATTR 6 (first)
    # 000138  CALL 1
    # 000146  LOAD_ATTR 9 (NULL|self + strip)
    # 000166  CALL 0
    # 000174  LOAD_FAST 2 (package)
    # 000176  COMPARE_OP 55 (!=)
    # 000180  POP_JUMP_IF_FALSE 1 (to 184)
    # 000182  RETURN_CONST 3 (None)
    # 000184  LOAD_FAST 0 (node)
    # 000186  LOAD_ATTR 2 (value)
    # 000206  LOAD_FAST 1 (name)
    # 000208  COMPARE_OP 40 (==)
    # 000212  POP_JUMP_IF_FALSE 2 (to 218)
    # 000214  LOAD_FAST 0 (node)
    # 000216  RETURN_VALUE
    # 000218  RETURN_CONST 3 (None)
def control_two_values(self, key):
    'Control: two different return values keep both returns.'
    if key in self.closed:
        self.log(key)
        return 'closed'
    self.queue(key)
    return 'queued'
