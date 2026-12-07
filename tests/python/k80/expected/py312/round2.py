def else_nested_try(worker, log):
    'Stop, then join.'
    try:
        worker.stop()
    except OSError:
        pass
    else:
        try:
            worker.join()
        except OSError:
            pass
def handler_then_branch(table, key, item):
    'Drop a mapped slot.'
    try:
        slot = table[item]
    except KeyError:
        return None
    if slot:
        try:
            del table[slot]
        except KeyError:
            pass
def guarded_release(self):
    try:
        done = self.done
    except AttributeError:
        return None
    if done:
        return None
    if self.quiet:
        self.release()
        return None
    try:
        self.release()
    except:
        pass
def locked_bare_return(self, emit):
    'Emit once.'
    with self.lock:
        if self.handle is None:
            return None
        emit(self.handle)
        self.handle = None
def guarded_insert(self, data, sink):
    if self.ready:
        if not self.paused:
            try:
                head = data[0:data.index(' ')]
            except ValueError:
                head = ''
            sink.append((head, data))
            return None
        return None
