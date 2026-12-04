def parse(value):
    try:
        return convert(value)
    except ValueError as error:
        return report(error)
    except:
        return None
