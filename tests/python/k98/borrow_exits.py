# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K98 fixture: 3.14 borrowed loads after copied exits, inlined comprehensions and try statements."""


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
            return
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
        if node is None: node = self
        elif node.owner is not self:
            raise ValueError(node)
        return node.render()

    def prune_line(self, name):
        self.items[:] = [item for item in self.items if item[0].lower() != name]; self.count = name

    def close_finally(self, code=None):
        try:
            self.stream.close()
        except:
            pass
        finally:
            self.done()
        raise SystemExit(code)
