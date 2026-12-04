def invoke(function):
    try:
        function()
    except:
        recover()
    return None
