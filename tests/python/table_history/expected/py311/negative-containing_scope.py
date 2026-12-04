class ActionTable:
    def invoke(self, active):
        (self.begin if active else self.finish)()
    routes = {'begin': invoke, 'finish': invoke}
    def begin(self):
        return 17
    def finish(self):
        return 23
