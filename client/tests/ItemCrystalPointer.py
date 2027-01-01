#!/usr/bin/env python3
"""Un Glow Crystal se reconoce por su modelo sólo si el catálogo trae el cristal.

Corre GetItemModel, HasOwnModel y las funciones de ItemGlow reales; las filas del
catálogo, el idioma y el nombre son dobles. Sin el cristal, GetItemModel(14, 100)
da el modelo de la manzana, y la manzana no se tiñe ni cambia de nombre.
"""
import argparse
from pathlib import Path
import re
import tempfile

from SceneObjectPointer import build_and_run, function, read_source


def between(source, first, after):
    start = source.index(first)
    return source[start:source.index(after, start)]


def method(source, name):
    found = re.search(rf"^\w+ CContentCatalog::{name}\(.*?^\}}", source, re.M | re.S)
    if not found:
        raise ValueError(f"no definition of CContentCatalog::{name}")
    return found.group() + "\n"


PREAMBLE = r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
struct ItemExtraData { bool Present=false; int Behavior=0; int Model=-1; };
struct CContentCatalog {
    int GetItemModel(int type) const;
    bool HasOwnModel(int type) const;
    const char* GetItemName(int) const { return "Glow Crystal"; }
} gContentCatalog;
struct { int GetLanguage() const { return 0; } } gUserSettings;
enum { USER_LANG_ENGLISH=0, MAX_USER_LANGUAGE=3 };
void Require(bool ok,const char* what) { if(!ok) { std::fprintf(stderr,"FALLO: %s\n",what); std::exit(1); } }
'''

MAIN = r'''
int main() {
    const int apple=GetItemIndex(14,0), crystal=GetItemIndex(14,100), mix=GetItemIndex(14,101);
    for(int level=0;level<16;++level) {
        Require(ItemGlow::CrystalGlowForModel(ItemModel(apple),level)==ItemGlow::kNone,"sin cristales en el catalogo: la manzana no se tine");
        Require(ItemGlow::CrystalNameForModel(ItemModel(apple),level)==nullptr,"sin cristales en el catalogo: la manzana conserva su nombre");
    }
    s_Items[crystal]={true,crystal,9000};
    Require(ItemGlow::CrystalNameForModel(ItemModel(apple),0)==nullptr && ItemGlow::CrystalGlowForModel(9000,0)==1,"con un solo cristal la manzana sigue siendo manzana");
    s_Items[mix]={true,mix,9001};
    Require(ItemGlow::CrystalGlowForModel(9000,2)==3 && ItemGlow::CrystalGlowForModel(9001,0)==13,"un cristal del catalogo se tine");
    Require(std::strcmp(ItemGlow::CrystalNameForModel(9000,0),"Cyan Glow Crystal")==0,"un cristal del catalogo tiene su nombre");
    Require(ItemGlow::CrystalNameForModel(ItemModel(apple),0)==nullptr,"con los cristales la manzana sigue siendo manzana");
    std::puts("Glow Crystal por modelo: sin catalogo, con cristales propios y manzana");
}
'''


def harness(revision=None):
    defines = read_source("src/game/item/ItemDefines.h", revision)
    catalog = read_source("src/assets/data/ContentCatalog.cpp", revision)
    glow = read_source("src/game/item/ItemGlow.cpp", revision)
    header = read_source("src/game/item/ItemGlow.h", revision)

    source = PREAMBLE
    source += between(defines, "constexpr int ITEM_MAX_SECTION", "// IDA:")
    source += function(defines, "GetItemSection") + "\n" + function(defines, "GetItemIndex") + "\n"
    source += "ItemExtraData s_Items[ITEM_MAX_EX];\n"
    source += method(catalog, "GetItemModel") + method(catalog, "HasOwnModel")
    source += "int ItemModel(int type) { return gContentCatalog.GetItemModel(type); }\n"
    source += "namespace ItemGlow {\n"
    source += between(header, "constexpr int kNone", "// El color de la paleta")
    source += between(glow, "// Eng, Spn, Por", "} // namespace")
    source += between(glow, "int CrystalGlow(int itemType", "Scope::Scope")
    source += "}\n"
    return source + MAIN


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mu-item-crystal-") as temp:
        print(build_and_run(Path(temp) / "current", harness(), args), end="")


if __name__ == "__main__":
    main()
