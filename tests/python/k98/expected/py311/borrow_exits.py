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
        try:
            self.stop()
        except:
            pass
        else:
            self.note(code)
        self.report(code)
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
        # FALLBACK code object 16; creation site recovered; body unavailable
        # bare handler crosses an unproven pending cleanup state
        ...
        # CPython 3.11, first line 80; 192 code bytes
        # 000000  RESUME 0
        # 000002  NOP
        # 000004  LOAD_FAST 0 (self)
        # 000006  LOAD_ATTR 0 (stream)
        # 000016  LOAD_METHOD 1 (close)
        # 000038  PRECALL 0
        # 000042  CALL 0
        # 000052  POP_TOP
        # 000054  JUMP_FORWARD 7 (to 70)
        # 000056  PUSH_EXC_INFO
        # 000058  POP_TOP
        # 000060  POP_EXCEPT
        # 000062  JUMP_FORWARD 3 (to 70)
        # 000064  COPY 3
        # 000066  POP_EXCEPT
        # 000068  RERAISE 1
        # 000070  LOAD_FAST 0 (self)
        # 000072  LOAD_METHOD 2 (done)
        # 000094  PRECALL 0
        # 000098  CALL 0
        # 000108  POP_TOP
        # 000110  JUMP_FORWARD 25 (to 162)
        # 000112  PUSH_EXC_INFO
        # 000114  LOAD_FAST 0 (self)
        # 000116  LOAD_METHOD 2 (done)
        # 000138  PRECALL 0
        # 000142  CALL 0
        # 000152  POP_TOP
        # 000154  RERAISE 0
        # 000156  COPY 3
        # 000158  POP_EXCEPT
        # 000160  RERAISE 1
        # 000162  LOAD_GLOBAL 7 (NULL + SystemExit)
        # 000174  LOAD_FAST 1 (code)
        # 000176  PRECALL 1
        # 000180  CALL 1
        # 000190  RAISE_VARARGS 1
        # exception table: 21 encoded bytes (validated)
        # exception bytes +0: 82 19 1c 00 9b 01 38 00 9c 02 20 03 9e 05 38 00
        # exception bytes +16: b8 16 41 0e 03
