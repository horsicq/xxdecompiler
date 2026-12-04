if enabled:
    try:
        from packet import hidden
    except ImportError:
        pass
else:
    marker = 'different'
probe('hidden')
