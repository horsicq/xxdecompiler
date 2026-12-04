'Future annotation values and their target keys have distinct slots.'
from __future__ import annotations
amount: int = 23
label: str = 'waiting'
if amount:
    active: bool = False
