'K87: module code that ends with a loop and a trailing pass (the shared\x0amodule exit keeps its own line). Compile only.'
pending = []
while pending:
    try:
        if pending[0]:
            state = pending.pop()
    except:
        state = None
pass
