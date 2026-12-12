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
        return None
    def finish(self, code):
        try:
            self.stop()
        except KeyError:
            pass
        except LookupError:
            return None
        self.report(code)
        return None
    def finish_else(self, code):
        try:
            self.stop()
        except:
            pass
        else:
            self.note(code)
        self.report(code)
        return None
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
        # finally suite crosses an unprotected effectful continuation
        ...
        # CPython 3.10, first line 80; 72 code bytes
        # 000000  SETUP_FINALLY 30 (to 62)
        # 000002  SETUP_FINALLY 7 (to 18)
        # 000004  LOAD_FAST 0 (self)
        # 000006  LOAD_ATTR 0 (stream)
        # 000008  LOAD_METHOD 1 (close)
        # 000010  CALL_METHOD 0
        # 000012  POP_TOP
        # 000014  POP_BLOCK
        # 000016  JUMP_FORWARD 13 (to 44)
        # 000018  POP_TOP
        # 000020  POP_TOP
        # 000022  POP_TOP
        # 000024  POP_EXCEPT
        # 000026  POP_BLOCK
        # 000028  LOAD_FAST 0 (self)
        # 000030  LOAD_METHOD 2 (done)
        # 000032  CALL_METHOD 0
        # 000034  POP_TOP
        # 000036  LOAD_GLOBAL 3 (SystemExit)
        # 000038  LOAD_FAST 1 (code)
        # 000040  CALL_FUNCTION 1
        # 000042  RAISE_VARARGS 1
        # 000044  POP_BLOCK
        # 000046  LOAD_FAST 0 (self)
        # 000048  LOAD_METHOD 2 (done)
        # 000050  CALL_METHOD 0
        # 000052  POP_TOP
        # 000054  LOAD_GLOBAL 3 (SystemExit)
        # 000056  LOAD_FAST 1 (code)
        # 000058  CALL_FUNCTION 1
        # 000060  RAISE_VARARGS 1
        # 000062  LOAD_FAST 0 (self)
        # 000064  LOAD_METHOD 2 (done)
        # 000066  CALL_METHOD 0
        # 000068  POP_TOP
        # 000070  RERAISE 0
