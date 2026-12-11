'K87 fixture: a try statement whose final suite is `pass` inside another\x0atry statement (compile only).'
def run_guarded(task, log):
    try:
        try:
            try:
                task.run()
            except:
                log.append(1)
        finally:
            pass
    finally:
        log.append(3)
def run_logged(task, log):
    try:
        try:
            try:
                task.run()
            except ValueError:
                log.append(1)
        finally:
            pass
    finally:
        try:
            log.pop()
        except:
            pass
