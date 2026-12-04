# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def handlers(work, cleanup):
    try:
        work()
    except E, error:
        recover(error)
    except (A, B) as error:
        recover(error)
    except:
        recover(None)
    else:
        done()
    finally:
        cleanup()
def managers(cm):
    with cm():
        work()
    with cm() as value:
        use(value)
    with cm(), cm() as other:
        use(other)
def protected(values, cm):
    for value in values:
        try:
            with cm() as entered:
                if entered:
                    continue
                if value:
                    break
                return entered
        except E, error:
            if error:
                continue
            break
        finally:
            cleanup()
def finally_exits(values):
    for value in values:
        try:
            work(value)
        finally:
            if value:
                break
            return value
