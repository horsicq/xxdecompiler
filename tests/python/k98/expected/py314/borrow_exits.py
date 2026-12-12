# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K98 fixture: 3.14 borrowed loads after copied exits, inlined comprehensions and try statements.'
class Node:
    def resolve(self, node):
        if node is None:
            node = self
        elif node.owner is not self:
            raise ValueError(node)
        return node.render()
    def pick(self, node):
        if node is None:
            node = self
        elif node.spare:
            node = 3
        return node.render()
    def prune(self, name):
        self.items[:] = [item for item in self.items if item[0].lower() != name]
    def keep(self, name):
        self.items = [item for item in self.items if item]
    def close(self, code=None):
        try:
            self.stream.close()
        except:
            pass
        raise SystemExit(code)
    def cancel(self, code):
        try:
            self.stop()
        except KeyError:
            pass
        except:
            pass
        self.report(code)
    def finish(self, code):
        try:
            self.stop()
        except KeyError:
            pass
        except LookupError:
            return None
        self.report(code)
    def finish_else(self, code):
        # FALLBACK code object 9; creation site recovered; body unavailable
        # 3.14 borrowed-load flags disagree with the recovered statement layout (offset 70)
        ...
        if False:
            self = None
        if False:
            self.count = None
        if False:
            self.items = None
        # CPython 3.14, first line 52; 122 code bytes
        # 000000  RESUME 0
        # 000002  NOP
        # 000004  LOAD_FAST_BORROW 0 (self)
        # 000006  LOAD_ATTR 1 (stop + NULL|self)
        # 000026  CALL 0
        # 000034  POP_TOP
        # 000036  LOAD_FAST_BORROW 0 (self)
        # 000038  LOAD_ATTR 3 (note + NULL|self)
        # 000058  LOAD_FAST_BORROW 1 (code)
        # 000060  CALL 1
        # 000068  POP_TOP
        # 000070  LOAD_FAST 0 (self)
        # 000072  LOAD_ATTR 5 (report + NULL|self)
        # 000092  LOAD_FAST 1 (code)
        # 000094  CALL 1
        # 000102  POP_TOP
        # 000104  LOAD_CONST 0 (None)
        # 000106  RETURN_VALUE
        # 000108  PUSH_EXC_INFO
        # 000110  POP_TOP
        # 000112  POP_EXCEPT
        # 000114  JUMP_BACKWARD_NO_INTERRUPT 23 (to 70)
        # 000116  COPY 3
        # 000118  POP_EXCEPT
        # 000120  RERAISE 1
        # exception table: 8 encoded bytes (validated)
        # exception bytes +0: 82 10 36 00 b6 02 3a 03
    def resolve_try(self, node):
        try:
            if node is None:
                node = self
            elif node.owner is not self:
                raise ValueError(node)
            return node.render()
        finally:
            self.done()
    def resolve_line(self, node):
        if node is None:
            node = self
        elif node.owner is not self:
            raise ValueError(node)
        return node.render()
    def prune_line(self, name):
        self.items[:] = [item for item in self.items if item[0].lower() != name]
        self.count = name
    def close_finally(self, code=None):
        # FALLBACK code object 13; creation site recovered; body unavailable
        # finally copy effects, execution count or pending exit are not proven
        ...
        if False:
            self = None
        if False:
            self.count = None
        if False:
            self.items = None
        # CPython 3.14, first line 80; 166 code bytes
        # 000000  RESUME 0
        # 000002  NOP
        # 000004  LOAD_FAST_BORROW 0 (self)
        # 000006  LOAD_ATTR 0 (stream)
        # 000026  LOAD_ATTR 3 (close + NULL|self)
        # 000046  CALL 0
        # 000054  POP_TOP
        # 000056  LOAD_FAST 0 (self)
        # 000058  LOAD_ATTR 5 (done + NULL|self)
        # 000078  CALL 0
        # 000086  POP_TOP
        # 000088  LOAD_GLOBAL 7 (SystemExit + NULL)
        # 000098  LOAD_FAST 1 (code)
        # 000100  CALL 1
        # 000108  RAISE_VARARGS 1
        # 000110  PUSH_EXC_INFO
        # 000112  POP_TOP
        # 000114  POP_EXCEPT
        # 000116  JUMP_BACKWARD_NO_INTERRUPT 31 (to 56)
        # 000118  COPY 3
        # 000120  POP_EXCEPT
        # 000122  RERAISE 1
        # 000124  PUSH_EXC_INFO
        # 000126  LOAD_FAST 0 (self)
        # 000128  LOAD_ATTR 5 (done + NULL|self)
        # 000148  CALL 0
        # 000156  POP_TOP
        # 000158  RERAISE 0
        # 000160  COPY 3
        # 000162  POP_EXCEPT
        # 000164  RERAISE 1
        # exception table: 17 encoded bytes (validated)
        # exception bytes +0: 82 1a 37 00 b7 02 3b 03 b9 05 3e 00 be 12 41 10
        # exception bytes +16: 03
