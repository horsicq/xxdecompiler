try:
    prepare()
except ValueError:
    if enabled:
        recover()
    else:
        finish()
after()
