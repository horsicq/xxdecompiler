# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K95 fixture: nested ifs that fall off the end of a function (3.10/3.11 copies).'
def add_tag(self, tag):
    'Add a tag.'
    if isinstance(tag, str):
        if tag not in self.tags:
            self.tags.append(tag)
        else:
            pass
    else:
        raise TypeError('tag must be a string: %s' % type(tag))
def report(self, out, example):
    'Report an example.'
    if self.verbose:
        if example.want:
            out('Trying:\x0a' + example.source)
        else:
            out('Nothing expected\x0a')
    else:
        pass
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
    # CPython 3.11, first line 34; 138 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (self)
    # 000004  LOAD_ATTR 0 (done)
    # 000014  POP_JUMP_FORWARD_IF_FALSE 2 (to 20)
    # 000016  LOAD_CONST 1 (None)
    # 000018  RETURN_VALUE
    # 000020  LOAD_FAST 0 (self)
    # 000022  LOAD_ATTR 1 (limit)
    # 000032  STORE_FAST 2 (limit)
    # 000034  LOAD_FAST 2 (limit)
    # 000036  POP_JUMP_FORWARD_IF_FALSE 46 (to 130)
    # 000038  LOAD_FAST 1 (file)
    # 000040  LOAD_METHOD 2 (tell)
    # 000062  PRECALL 0
    # 000066  CALL 0
    # 000076  LOAD_FAST 2 (limit)
    # 000078  COMPARE_OP 4 (>)
    # 000084  POP_JUMP_FORWARD_IF_FALSE 24 (to 134)
    # 000086  LOAD_FAST 0 (self)
    # 000088  LOAD_METHOD 3 (roll)
    # 000110  PRECALL 0
    # 000114  CALL 0
    # 000124  POP_TOP
    # 000126  LOAD_CONST 1 (None)
    # 000128  RETURN_VALUE
    # 000130  LOAD_CONST 1 (None)
    # 000132  RETURN_VALUE
    # 000134  LOAD_CONST 1 (None)
    # 000136  RETURN_VALUE
