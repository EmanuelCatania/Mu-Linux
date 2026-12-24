"""Helpers de CharacterClass.h (0.99) para los arneses que extraen funciones.

Las funciones del cliente que dependen de la clase pasan por
src/game/core/CharacterClass.h (el Dark Lord es la clase 4 y las cuentas del
0.97k eran de cuatro clases).  Los arneses compilan cada función suelta, así
que necesitan esos helpers: se copian del header real, no se reescriben acá.
Con una revisión anterior al header devuelve '' y la función vieja compila
como antes.
"""

import re

from SceneObjectPointer import read_source

PATTERNS = (
    r"constexpr int MODEL_BODY_DARK_LORD\s*=[^;]+;",
    r"inline int CharacterClass_BodyModel\(int base, int step, int part\)\s*\{.*?\n\}",
    r"inline int CharacterClass_BodyModel\(BYTE classByte, int part\)\s*\{.*?\n\}",
    r"inline bool CharacterClass_IsHighClass\(BYTE classByte\)\s*\{.*?\n\}",
    r"constexpr int MODEL_FACE_DARK_LORD\s*=[^;]+;",
    r"inline int CharacterCreate_FaceModel\(int cls\)[^\n]*",
    r"inline bool CharacterCreate_IsFaceModel\(int type\)[^\n]*",
)

VERSION = """
#ifndef MU_VERSION
#define MU_VERSION_098 9800
#define MU_VERSION_099 9900
#define MU_VERSION MU_VERSION_099
#endif
"""


def class_support(revision=None):
    try:
        header = read_source("src/game/core/CharacterClass.h", revision)
    except Exception:
        return ""
    pieces = [match.group() for match in (re.search(pattern, header, re.S) for pattern in PATTERNS) if match]
    return VERSION + "\n".join(pieces) + "\n" if pieces else ""
