def fused(worker, stream):
    try:
        worker.run(stream)
    except KeyError as error:
        worker.report(error)
        raise
    finally:
        stream.close()
    return stream
def fused_else(worker, stream):
    try:
        worker.run(stream)
    except KeyError as error:
        worker.report(error)
    else:
        worker.done()
    finally:
        stream.close()
    return stream
def one_line_try_pass(worker, stream):
    try:
        worker.run(stream)
    except KeyError as error:
        worker.report(error)
        raise
    finally:
        stream.close()
    return stream
def nested_try_pass(worker, stream):
    try:
        try:
            worker.run(stream)
        except KeyError as error:
            worker.report(error)
            raise
        pass
    finally:
        stream.close()
    return stream
def nested_else_pass(worker, stream):
    try:
        try:
            worker.run(stream)
        except KeyError as error:
            worker.report(error)
        else:
            worker.done()
        pass
    finally:
        stream.close()
    return stream
def return_arm(value):
    try:
        if value:
            return 1
        return 2
    finally:
        cleanup(value)
def return_arm_pass(value):
    try:
        if value:
            return 1
        pass
    finally:
        cleanup(value)
    return 2
def raise_arm_pass(value):
    try:
        if value:
            raise ValueError(value)
        pass
    finally:
        cleanup(value)
def two_jumps_pass(a, b):
    try:
        if a and b:
            return 1
        pass
    finally:
        cleanup(a)
def two_jumps(a, b):
    try:
        if a and b:
            return 1
    finally:
        cleanup(a)
