class ActionTable:
    def invoke(self, active):
        if active:
            (None or None or self.begin)()
            return None
        (None or None or self.finish)()
    routes = {'begin': invoke, 'finish': invoke}
    def begin(self):
        return 17
    def finish(self):
        return 23
