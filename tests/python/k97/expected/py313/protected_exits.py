'K97 fixture: tests before a terminal try whose false edges reach implicit `return None` copies.'
def close(stream):
    if stream.raw is not None:
        if not stream.closed:
            try:
                stream.flush()
            except OSError:
                pass
            return None
        return None
def feed(reader, data):
    if reader.transport is not None:
        if not reader.paused:
            if len(data) > reader.limit:
                try:
                    reader.pause()
                except NotImplementedError:
                    reader.transport = None
                return None
            return None
        return None
def release(lock, owner):
    if lock.held or owner.waiting:
        try:
            lock.release()
        except RuntimeError:
            pass
def shutdown(proc):
    if proc.alive:
        if proc.code is None:
            try:
                proc.kill()
            except ProcessLookupError:
                proc.code = -1
            except OSError:
                pass
            return None
        return None
