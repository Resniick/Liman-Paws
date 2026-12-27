"""Pieces for the chess table and the ice cream seller."""
import numpy as np

from liman_build import WHITE, Build, dyed, paint

SQUARE = 6.0          # cm, of the chess board. AChessTable counts with the same numbers.
BOARD_TOP = 73.2      # cm above the ground


def chess_table():
    """A small table with a board laid into its top. The white side faces -X, where the cat sits."""
    b = Build("SM_ChessTable")
    b.box("Wood", paint("#6b4327"), (64, 64, 3), (0, 0, 69), edge=1.0, grain="y")
    b.box("Wood", paint("#3c2415"), (52, 52, 0.8), (0, 0, 72), edge=0.2)
    for rank in range(8):
        for file in range(8):
            light = (rank + file) % 2 == 1
            b.box("Enamel", "#e9ddbc" if light else "#5b3a22", (SQUARE, SQUARE, 0.4), (-21 + rank * SQUARE, -21 + file * SQUARE, BOARD_TOP - 0.4), edge=0.02)
    b.lathe("Wood", paint("#4a2e1b"), [(15, 0), (16, 2), (6, 5), (3.6, 12), (4.4, 30), (3.0, 48), (4.6, 62), (9, 69), (0, 69)], detail=16)
    b.solid((-32, -32, 66), (32, 32, BOARD_TOP))
    b.drum([(16, 0), (7, 5), (5, 69)])
    return b


def _foot(b, wide, high):
    """What every chessman stands on."""
    b.lathe("Enamel", dyed(1.0), [(0, 0), (wide, 0), (wide, 0.5), (wide * 0.82, 0.9), (wide * 0.82, 1.2), (wide * 0.55, 1.7), (wide * 0.34, high), (0, high)], detail=18)


def chess_pawn():
    b = Build("SM_ChessPawn")
    _foot(b, 1.9, 3.6)
    b.lathe("Enamel", dyed(1.0), [(0, 3.3), (1.25, 3.4), (1.25, 3.8), (0.6, 4.0), (1.15, 4.7), (1.15, 5.3), (0.6, 6.0), (0, 6.1)], detail=18)
    return b


def chess_rook():
    b = Build("SM_ChessRook")
    _foot(b, 2.2, 3.0)
    b.lathe("Enamel", dyed(1.0), [(0, 2.6), (1.3, 2.8), (1.2, 6.0), (1.9, 6.4), (1.9, 7.8), (1.3, 7.8), (1.3, 7.0), (0, 7.0)], detail=18, sharp=30)
    for i in range(6):
        a = i * np.pi / 3
        b.box("Enamel", dyed(1.0), (0.9, 0.9, 0.9), (1.6 * np.cos(a), 1.6 * np.sin(a), 7.7), yaw=np.degrees(a), edge=0.1)
    return b


def chess_knight():
    b = Build("SM_ChessKnight")
    _foot(b, 2.1, 2.6)
    b.tube("Enamel", dyed(1.0), [(-0.5, 0, 2.2), (-1.1, 0, 4.2), (-0.4, 0, 6.2), (0.3, 0, 7.0)], (1.5, 1.2, 1.15, 1.1), 12)
    b.tube("Enamel", dyed(1.0), [(-0.3, 0, 6.8), (0.9, 0, 6.6), (2.4, 0, 5.4)], (1.3, 1.0, 0.65), 12)  # the nose
    for s in (-1, 1):
        b.tube("Enamel", dyed(1.0), [(-0.4, s * 0.55, 7.4), (-0.6, s * 0.75, 8.8)], (0.45, 0.08), 8)    # ears
        b.lathe("Enamel", dyed(0.25), [(0, 0), (0.22, 0.2), (0, 0.4)], (0.75, s * 1.05, 6.7), detail=8)
    return b


def chess_bishop():
    b = Build("SM_ChessBishop")
    _foot(b, 2.1, 3.4)
    b.lathe("Enamel", dyed(1.0), [(0, 3.0), (1.3, 3.2), (1.3, 3.6), (0.7, 4.0), (1.2, 5.6), (1.25, 6.6), (0.8, 7.8), (0.2, 8.4), (0.5, 8.8), (0.5, 9.2), (0, 9.4)], detail=18)
    b.box("Enamel", dyed(0.3), (2.8, 0.25, 0.3), (0.3, 0, 6.6), pitch=40, edge=0.05)
    return b


def chess_queen():
    b = Build("SM_ChessQueen")
    _foot(b, 2.4, 4.2)
    b.lathe("Enamel", dyed(1.0), [(0, 3.8), (1.5, 4.0), (1.5, 4.4), (0.8, 4.9), (1.0, 7.0), (1.7, 9.0), (1.2, 9.2), (0.9, 9.6), (0.4, 9.9), (0.6, 10.3), (0, 10.7)], detail=18)
    for i in range(8):
        a = i * np.pi / 4
        b.lathe("Enamel", dyed(1.0), [(0, 0), (0.35, 0.35), (0, 0.7)], (1.55 * np.cos(a), 1.55 * np.sin(a), 8.9), detail=8)
    return b


def chess_king():
    b = Build("SM_ChessKing")
    _foot(b, 2.5, 4.4)
    b.lathe("Enamel", dyed(1.0), [(0, 4.0), (1.6, 4.2), (1.6, 4.6), (0.9, 5.1), (1.05, 7.4), (1.7, 9.4), (1.3, 9.8), (0, 10.2)], detail=18)
    b.box("Enamel", dyed(1.0), (0.55, 0.55, 2.4), (0, 0, 10.0), edge=0.1)
    b.box("Enamel", dyed(1.0), (0.55, 1.7, 0.55), (0, 0, 11.2), edge=0.1)
    return b


def board_mark():
    """A thin ring that lies on a square: the one that is chosen, and where it may go."""
    b = Build("SM_BoardMark")
    for s in (-1, 1):
        b.box("Glow", dyed(1.0), (SQUARE - 0.3, 0.5, 0.15), (0, s * (SQUARE / 2 - 0.4), 0), edge=0.02)
        b.box("Glow", dyed(1.0), (0.5, SQUARE - 1.3, 0.15), (s * (SQUARE / 2 - 0.4), 0, 0), edge=0.02)
    return b


def ice_paddle():
    """The long steel paddle of a dondurma seller. Its hand is at the origin, its end along +X."""
    b = Build("SM_IcePaddle")
    b.tube("Iron", "#d9d9d4", [(-12, 0, 0), (78, 0, 0)], 0.9, 8)
    b.tube("Wood", paint("#7a4a2a"), [(-14, 0, 0), (4, 0, 0)], 1.8, 12)
    b.box("Brass", "#d2d2cc", (12, 5, 0.5), (83, 0, -0.25), edge=0.2)
    return b


def ice_cone():
    """A cone with a scoop on it. Its tip is at the origin."""
    b = Build("SM_IceCone")
    b.lathe("Sand", "#c98f4e", [(0, 0), (3.4, 11), (3.0, 11), (0, 1.6)], detail=14)
    b.lathe("Fruit", "#f4ead2", [(0, 9), (3.6, 11), (4.0, 13), (3.0, 16), (1.6, 17.8), (0, 18.2)], detail=16)
    return b


def sea_bream():
    """A sea bream, 22 cm long, facing +X, with the middle of it at the origin."""
    b = Build("SM_SeaBream")
    body = [(0, -8), (1.2, -7), (2.6, -4), (4.0, 0), (3.8, 3), (2.8, 6), (1.4, 8), (0, 9)]
    b.lathe("Enamel", paint("#c3d0d8"), body, pitch=-90, detail=16, squash=(1, 0.38))
    b.plank("Enamel", "#46545e", [(-7, 0), (-12.5, 3.6), (-11, 0), (-12.5, -3.6)], 0.35)     # tail
    b.plank("Enamel", "#46545e", [(-4, 3.2), (1, 5.8), (3.5, 3.4)], 0.3)                      # back fin
    for s in (-1, 1):
        b.lathe("Enamel", "#14181c", [(0, 0), (0.55, 0.3), (0, 0.7)], (5.6, s * 0.95, 0.5), detail=8)   # eye
        b.lathe("Enamel", "#2a3238", [(0, 0), (0.9, 0.2), (0, 0.4)], (2.6, s * 1.4, 1.0), detail=8)     # the dark spot behind the gill
    return b


PIECES = {"ChessTable": chess_table, "ChessPawn": chess_pawn, "ChessKnight": chess_knight, "ChessBishop": chess_bishop, "ChessRook": chess_rook,
          "ChessQueen": chess_queen, "ChessKing": chess_king, "BoardMark": board_mark, "IcePaddle": ice_paddle, "IceCone": ice_cone, "SeaBream": sea_bream}
