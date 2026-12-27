"""What each of the six wears. Pieces are put on from the inside out, so each lies on the ones before it."""
from dataclasses import dataclass

import numpy as np

import person_clothes as wear


@dataclass
class Piece:
    kind: str           # how it is painted, see person_paint.py
    thing: object       # the mesh
    before: np.ndarray  # where each point was before the cloth fell: patterns and bones go by that
    cloth: bool = True


def _add(pieces, kind, made, cloth=True):
    pieces.append(Piece(kind, made[0], made[1], cloth))
    return made[0]


def _shoes(pieces, kind):
    for thing, before, local in wear.shoes(kind):
        pieces.append(Piece("shoes", thing, before, False))


def ayse(look, body, p):
    legs = _add(p, "skirt", wear.skirt(look, [body]))
    top = _add(p, "top", wear.top(look, [body, legs], hem_at=86, ease=1.7, waist=2.6, neck=8.4, front=1.0, grow=0.10))
    head = p.head
    _add(p, "scarf", wear.headscarf(look, [head, top]))
    _add(p, "scarf", wear.knot(look), False)
    _shoes(p, "flat")


def kemal(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=1.0, hem_at=6.5, leg=7.7))
    _add(p, "top", wear.top(look, [body, legs], hem_at=91, ease=1.9, waist=1.6, neck=6.7, grow=0.10, stiff=1.6))
    _add(p, "roll", wear.collar(look, high=4.6, roll=True), False)
    _add(p, "cap", wear.flat_cap(look), False)
    _shoes(p, "boot")


def elif_(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=0.7, hem_at=6.5, leg=6.3))
    _add(p, "top", wear.top(look, [body, legs], hem_at=91, ease=1.8, waist=1.9, neck=8.0, front=0.8, grow=0.11))
    _shoes(p, "sneaker")


def osman(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=0.9, hem_at=6.0, leg=7.5))
    top = _add(p, "top", wear.top(look, [body, legs], hem_at=90, ease=1.4, waist=1.0, neck=5.9, grow=0.10))
    vest = _add(p, "vest", wear.vest(look, [body, legs, top]))
    _add(p, "collar", wear.collar(look), False)
    _add(p, "buttons", wear.buttons(vest, (92, 98.5, 105, 111.5, 118)), False)
    _shoes(p, "loafer")


def zeynep(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=1.3, hem_at=13, leg=9.3, stiff=1.5))
    top = _add(p, "top", wear.top(look, [body, legs], sleeve=1.12, hem_at=88, ease=1.6, waist=1.6, neck=5.4, grow=0.11))
    _add(p, "collar", wear.collar(look, high=3.0), False)
    _add(p, "buttons", wear.buttons(top, (94, 102, 110, 118, 126, 134), radius=0.45), False)
    _add(p, "glasses", wear.glasses(look), False)
    _shoes(p, "loafer")


def deniz(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=0.8, hem_at=6.5, leg=6.8))
    top = _add(p, "top", wear.top(look, [body, legs], sleeve=0.62, hem_at=87, ease=1.4, waist=1.3, neck=8.0, front=0.4, grow=0.09))
    apron = _add(p, "apron", wear.apron(look, [body, legs, top]))
    for s in (1, -1):
        _add(p, "strap", wear.strap([top, apron], [(10, 7.2 * s, 125), (7, 8.6 * s, 135), (0, 9.6 * s, 146), (-7, 7.0 * s, 146), (-9.5, 0, 143)]), False)
        _add(p, "strap", wear.strap([top, apron], [(5, 15.6 * s, 101), (-2, 16.5 * s, 101.5), (-8, 11 * s, 102), (-10.5, 0, 102)]), False)
    _add(p, "hat", wear.straw_hat(look), False)
    _shoes(p, "sneaker")


def ihsan(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=1.2, hem_at=6.0, leg=8.0))
    top = _add(p, "top", wear.top(look, [body, legs], hem_at=90, ease=1.5, waist=1.2, neck=6.0, grow=0.10))
    vest = _add(p, "vest", wear.vest(look, [body, legs, top]))
    _add(p, "collar", wear.collar(look), False)
    _add(p, "buttons", wear.buttons(vest, (92, 99, 106, 113)), False)
    _add(p, "cap", wear.flat_cap(look), False)
    _shoes(p, "loafer")


def yusuf(look, body, p):
    legs = _add(p, "legs", wear.trousers(look, [body], ease=1.6, hem_at=6.5, leg=8.4))
    top = _add(p, "top", wear.top(look, [body, legs], hem_at=89, ease=1.7, waist=1.4, neck=7.0, grow=0.10))
    vest = _add(p, "vest", wear.vest(look, [body, legs, top], hem_at=94.0, vee=30.0))
    _add(p, "collar", wear.collar(look), False)
    _add(p, "buttons", wear.buttons(vest, (97, 104, 111), radius=0.7), False)
    _add(p, "fez", wear.fez(look), False)
    _shoes(p, "loafer")


class Pieces(list):
    head = None  # the bare head, for what is laid over it


def dress(name, look, body, head):
    pieces = Pieces()
    pieces.head = head
    {"Ayse": ayse, "Kemal": kemal, "Elif": elif_, "Osman": osman, "Zeynep": zeynep, "Deniz": deniz, "Ihsan": ihsan, "Yusuf": yusuf}[name](look, body, pieces)
    return pieces
