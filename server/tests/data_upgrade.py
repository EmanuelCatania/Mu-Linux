"""Prueba la mezcla de `mu-data upgrade` (Common/DataUpgrade.cpp) con datos armados.

Tres carpetas: la base (fábrica de la versión anterior), el destino (la base
con ediciones del admin) y la fábrica nueva.  Comprueba que lo nuevo llega, que
lo editado no se pisa, que lo borrado no vuelve y que correrlo dos veces no
cambia nada.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
common = root / 'Source/MuServer/Common'
parser = argparse.ArgumentParser()
parser.add_argument('--architecture', default='x64', choices=['Win32', 'x64'])
args = parser.parse_args()

DRIVER = r'''
#include "DataUpgrade.h"
#include <cstdio>
#include <string>
int main(int argc, char** argv)
{
	std::string error;
	if (argc == 4 && std::string(argv[1]) == "manifest")
	{
		if (!DataUpgradeWriteManifest(argv[2], argv[3], error)) { std::fprintf(stderr, "%s\n", error.c_str()); return 1; }
		return 0;
	}
	if (argc >= 4 && std::string(argv[1]) == "upgrade")
	{
		DataUpgradeOptions options;
		options.Factory = argv[2];
		options.Target = argv[3];
		if (argc >= 5) options.Baseline = argv[4];
		for (int n = 5; n < argc; n++) options.Baselines.push_back(argv[n]);
		DataUpgradeReport report;
		if (!DataUpgradeRun(options, report, error)) { std::fprintf(stderr, "%s\n", error.c_str()); return 1; }
		for (const std::string& line : report.Lines) std::printf("%s\n", line.c_str());
		for (const std::string& line : report.KeyClashes) std::printf("CLASH %s\n", line.c_str());
		if (!report.BaselineUsed.empty()) std::printf("BASE %s\n", report.BaselineUsed.c_str());
		std::printf("TOTAL added=%d replaced=%d merged=%d pending=%d rowsAdded=%d rowsUpdated=%d conflicts=%d nobase=%d\n",
			report.FilesAdded, report.FilesReplaced, report.FilesMerged, report.FilesPending, report.RowsAdded, report.RowsUpdated, report.Conflicts, report.NoBaseline ? 1 : 0);
		return 0;
	}
	return 2;
}
'''

ITEM_BASE = '''//=====
//	SWORDS
//=====
0
//Index	Name	Dmg
0	"Kris"	6
1	"Short Sword"	3
2	"Rapier"	9
end

//=====
//	AXES
//=====
1
0	"Small Axe"	1
1	"Hand Axe"	4
end
'''

ITEM_ADMIN = '''//=====
//	SWORDS
//=====
0
//Index	Name	Dmg
0	"Kris"	6
1	"Short Sword"	300	// la subí
2	"Rapier"	9
50	"Espada del admin"	99
end

//=====
//	AXES
//=====
1
0	"Small Axe"	1
end
'''

ITEM_NEW = '''//=====
//	SWORDS
//=====
0
//Index	Name	Dmg
0	"Kris"	7
1	"Short Sword"	4
2	"Rapier"	9
3	"Katana"	16
end

//=====
//	AXES
//=====
1
0	"Small Axe"	1
1	"Hand Axe"	4
2	"Double Axe"	14
end

//=====
//	MACES
//=====
2
0	"Mace"	7
1	"Morning Star"	13
end
'''

SKILL_BASE = '//Index\tName\n1\t"Poison"\t12\n2\t"Meteorite"\t21\nend\n'
SKILL_NEW = '//Index\tName\n1\t"Poison"\t12\n2\t"Meteorite"\t21\n3\t"Lightning"\t17\nend\n'

DAT_BASE = '[Info]\n; primera\nA=1\n\n; segunda\nB=2\n'
DAT_ADMIN = '[Info]\r\n; primera\r\nA=1\r\n\r\n; segunda\r\nB=20\r\n'
DAT_NEW = '[Info]\n; primera\nA=10\n\n; segunda\nB=2\n\n; tercera, nueva\nC=3\n\n[Otra]\nD=4\n'

TOML_BASE = '# ayuda\n\n# Mace\n[000]\nglow = [1, 2, 3]\n\n# Flail\n[001]\nglow = [4, 5, 6]\n'
TOML_ADMIN = '# ayuda\n\n# Mace\n[000]\nglow = [1, 2, 3]\n\n# Flail\n[001]\nglow = [9, 9, 9]\n'
TOML_NEW = '# ayuda nueva\n\n# Mace\n[000]\nglow = [1, 2, 3]\nstack = 5\n\n# Flail\n[001]\nglow = [4, 5, 6]\n\n# Great Scepter\n[008]\nglow = [7, 7, 7]\n'

SPAWN_BASE = 'npc = [\n  { monster = 1 },\n]\n'
SPAWN_ADMIN = 'npc = [\n  { monster = 1 },\n  { monster = 99 },\n]\n'
SPAWN_NEW = 'npc = [\n  { monster = 1 },\n  { monster = 2 },\n]\n'


def write(folder, files):
    for name, content in files.items():
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(content, bytes):
            path.write_bytes(content)
        else:
            path.write_bytes(content.encode('utf-8'))


def text(path):
    return path.read_bytes().decode('utf-8')


def check(condition, message):
    if not condition:
        raise SystemExit('FALLA: ' + message)


with tempfile.TemporaryDirectory(prefix='mu-data-upgrade-') as temp:
    path = Path(temp)
    (path / 'main.cpp').write_text(DRIVER, encoding='utf-8')
    if os.name == 'nt':
        (path / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.21)\nproject(DataUpgradeTest LANGUAGES CXX)\n'
            'add_executable(upgrade_test main.cpp "%s")\n'
            'target_include_directories(upgrade_test PRIVATE "%s")\n'
            'target_compile_features(upgrade_test PRIVATE cxx_std_17)\n'
            'if(MSVC)\n  target_compile_options(upgrade_test PRIVATE /utf-8)\nendif()\n'
            % ((common / 'DataUpgrade.cpp').as_posix(), common.as_posix()), encoding='utf-8')
        subprocess.run(['cmake', '-S', temp, '-B', str(path / 'build'), '-G', 'Visual Studio 17 2022', '-A', args.architecture], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(['cmake', '--build', str(path / 'build'), '--config', 'Release'], check=True, stdout=subprocess.DEVNULL)
        binary = path / 'build/Release/upgrade_test.exe'
    else:
        binary = path / 'upgrade_test'
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-I', str(common), str(path / 'main.cpp'), str(common / 'DataUpgrade.cpp'), '-o', str(binary)], check=True)

    def run(*arguments):
        result = subprocess.run([str(binary), *map(str, arguments)], check=True, capture_output=True)
        return result.stdout.decode('utf-8', 'replace')

    base, admin, new = path / 'base', path / 'admin', path / 'new'
    write(base, {
        'Item/Item.txt': ITEM_BASE, 'Skill/Skill.txt': SKILL_BASE, 'Config.dat': DAT_BASE, 'Items/02-maces.toml': TOML_BASE,
        'Maps/Spawns.toml': SPAWN_BASE, 'Terrain/T.att': b'\x00\x01\x02', 'Gone.txt': '1\t"a"\nend\n', 'Same.txt': '1\t"x"\nend\n',
        'Text/Item.txt': '//Index\tTexto\nend\n', 'Event/Bc.dat': '0\n5\t1\t5\nend\n',
    })
    write(admin, {
        'Item/Item.txt': ITEM_ADMIN, 'Skill/Skill.txt': SKILL_BASE, 'Config.dat': DAT_ADMIN, 'Items/02-maces.toml': TOML_ADMIN,
        'Maps/Spawns.toml': SPAWN_ADMIN, 'Terrain/T.att': b'\x00\x01\x02', 'Same.txt': '1\t"x editado"\nend\n', 'Propio.txt': 'del admin\n',
        'Text/Item.txt': '//Index\tTexto\n// mis textos\n9\t"nueve"\nend\n', 'Event/Bc.dat': '0\n5\t9\t9\nend\n',
    })
    write(new, {
        'Item/Item.txt': ITEM_NEW, 'Skill/Skill.txt': SKILL_NEW, 'Config.dat': DAT_NEW, 'Items/02-maces.toml': TOML_NEW,
        'Maps/Spawns.toml': SPAWN_NEW, 'Terrain/T.att': b'\x00\x01\x03', 'Gone.txt': '1\t"a"\nend\n', 'Same.txt': '1\t"x"\nend\n',
        'Nuevo/Kalima.txt': '1\t"k"\nend\n', 'Text/Item.txt': '//Index\tTexto\n5\t"cinco"\nend\n', 'Event/Bc.dat': '0\n5\t1\t5\n6\t2\t6\nend\n',
    })
    shutil.copytree(admin, path / 'sinbase')

    run('manifest', base, path / 'base.txt')
    out = run('upgrade', new, admin, path / 'base.txt')
    check('added=1 replaced=2 merged=5 pending=1 rowsAdded=9 rowsUpdated=3 conflicts=1 nobase=0' in out, 'totales inesperados:\n' + out)

    item = text(admin / 'Item/Item.txt')
    check('0\t"Kris"\t7\n' in item, 'la fila que el admin no tocó tenía que actualizarse')
    check('1\t"Short Sword"\t300\t// la subí\n' in item, 'la fila editada por el admin tenía que quedar')
    check('50\t"Espada del admin"\t99\n' in item, 'la fila propia del admin tenía que quedar')
    check('"Hand Axe"' not in item, 'la fila que borró el admin no tenía que volver')
    check('2\t"Rapier"\t9\n3\t"Katana"\t16\n' in item, 'la fila nueva va detrás de la anterior de fábrica')
    check('0\t"Small Axe"\t1\n2\t"Double Axe"\t14\nend\n' in item, 'la fila nueva de la sección 1 va en su sección')
    check(item.endswith('\n//=====\n//\tMACES\n//=====\n2\n0\t"Mace"\t7\n1\t"Morning Star"\t13\nend\n'), 'la sección nueva va completa al final:\n' + item)
    check(item.count('"Katana"') == 1 and item.count('MACES') == 1, 'nada duplicado')

    check(text(admin / 'Skill/Skill.txt') == SKILL_NEW, 'archivo sin editar: queda el de fábrica')
    check((admin / 'Terrain/T.att').read_bytes() == b'\x00\x01\x03', 'binario sin editar: queda el de fábrica')

    dat = text(admin / 'Config.dat')
    check(dat == '[Info]\r\n; primera\r\nA=10\r\n\r\n; segunda\r\nB=20\r\n\r\n; tercera, nueva\r\nC=3\r\n\r\n[Otra]\r\nD=4\r\n', 'claves del .dat:\n' + repr(dat))

    toml = text(admin / 'Items/02-maces.toml')
    check(toml == '# ayuda\n\n# Mace\n[000]\nglow = [1, 2, 3]\nstack = 5\n\n# Flail\n[001]\nglow = [9, 9, 9]\n\n# Great Scepter\n[008]\nglow = [7, 7, 7]\n', 'tablas del .toml:\n' + repr(toml))

    check(text(admin / 'Maps/Spawns.toml') == SPAWN_ADMIN, 'el archivo entero editado no se pisa')
    check(text(admin / 'Maps/Spawns.toml.nuevo') == SPAWN_NEW, 'la versión de fábrica queda al lado')
    check(not (admin / 'Gone.txt').exists(), 'el archivo que borró el admin no vuelve')
    check(text(admin / 'Same.txt') == '1\t"x editado"\nend\n', 'si la fábrica no cambió, la edición queda')
    check(text(admin / 'Nuevo/Kalima.txt') == '1\t"k"\nend\n', 'el archivo nuevo se copia')
    check(text(admin / 'Propio.txt') == 'del admin\n', 'lo propio del admin no se toca')
    check(text(admin / 'Text/Item.txt') == '//Index\tTexto\n// mis textos\n9\t"nueve"\n5\t"cinco"\nend\n', 'un script que en la base no tenía filas recibe las nuevas')
    check(text(admin / 'Event/Bc.dat') == '0\n5\t9\t9\n6\t2\t6\nend\n', 'un .dat con formato de script se mezcla por fila')

    backups = list((admin / '.mu-data/backup').iterdir())
    check(len(backups) == 1 and text(backups[0] / 'Item/Item.txt') == ITEM_ADMIN, 'copia de lo cambiado')
    check('CONFLICTO' in text(admin / '.mu-data/upgrade.log'), 'el conflicto queda en el registro')

    before = {p: p.read_bytes() for p in admin.rglob('*') if p.is_file()}
    out = run('upgrade', new, admin, path / 'base.txt')
    check(out.strip() == 'TOTAL added=0 replaced=0 merged=0 pending=0 rowsAdded=0 rowsUpdated=0 conflicts=0 nobase=0', 'la segunda corrida no hace nada:\n' + out)
    check(before == {p: p.read_bytes() for p in admin.rglob('*') if p.is_file()}, 'la segunda corrida no toca archivos')

    # Sin base: sólo se agrega lo que falta; nada se reemplaza.
    out = run('upgrade', new, path / 'sinbase')
    check('replaced=0' in out and 'rowsUpdated=0' in out and 'nobase=1' in out, 'sin base no se reemplaza nada:\n' + out)
    item = text(path / 'sinbase/Item/Item.txt')
    check('0\t"Kris"\t6\n' in item and '"Katana"' in item and 'MACES' in item, 'sin base: filas nuevas sí, cambios no')
    check((path / 'sinbase/Terrain/T.att').read_bytes() == b'\x00\x01\x02', 'sin base: el binario queda')

    # Índices ocupados: el admin tiene un monstruo propio donde la versión trae
    # otro.  Dos casos: uno que la versión agrega ahora (144, viene de la 0.98)
    # y uno que ya estaba en la base y el admin había reemplazado (152, viene
    # de la 0.97).  El aviso no depende de la base y se repite en cada corrida.
    mbase, madmin, mnew = path / 'mbase', path / 'madmin', path / 'mnew'
    write(mbase, {'Monster/Monster.txt': '//Index\tName\n1\t"Bull"\t5\n152\t"Karane"\t9\nend\n'})
    write(madmin, {'Monster/Monster.txt': '//Index\tName\n1\t"Bull"\t50\n144\t"Jefe del admin"\t1\n152\t"Mi monstruo"\t9\nend\n'})
    write(mnew, {'Monster/Monster.txt': '//Index\tName\n1\t"Bull"\t5\n144\t"Aegis"\t7\n152\t"Karane"\t9\nend\n'})
    run('manifest', mbase, path / 'mbase.txt')
    out = run('upgrade', mnew, madmin, path / 'mbase.txt')
    clashes = [line for line in out.splitlines() if line.startswith('CLASH ')]
    check(len(clashes) == 2 and '144' in clashes[0] and 'Jefe del admin' in clashes[0] and 'Aegis' in clashes[0], 'índice ocupado por una fila nueva:\n' + out)
    check('152' in clashes[1] and 'Mi monstruo' in clashes[1] and 'Karane' in clashes[1], 'índice ocupado desde antes:\n' + out)
    check('"Jefe del admin"' in text(madmin / 'Monster/Monster.txt') and '"Aegis"' not in text(madmin / 'Monster/Monster.txt'), 'la fila del admin queda')
    check('1\t"Bull"\t50' in text(madmin / 'Monster/Monster.txt'), 'una fila editada con el mismo nombre no es un índice ocupado')
    out = run('upgrade', mnew, madmin, path / 'mbase.txt')
    check(out.count('CLASH ') == 2, 'el aviso se repite hasta que se resuelve:\n' + out)

    # Dos líneas anteriores posibles: gana la que más se parece al destino.  Un
    # volumen que viene de la línea vieja con un ítem que cambió de nombre en la
    # del medio no da aviso (la fila es la de su base y se actualiza sola); con
    # la base equivocada sí lo daría.
    old, mid, vol, cur = path / 'old', path / 'mid', path / 'vol', path / 'cur'
    write(old, {'Item/Item.txt': '0\n1\t"Divine Sword"\t5\n2\t"Kris"\t1\n3\t"Rapier"\t2\nend\n'})
    write(mid, {'Item/Item.txt': '0\n1\t"Absolute Sword"\t5\n2\t"Kris"\t10\n3\t"Rapier"\t20\nend\n'})
    write(vol, {'Item/Item.txt': '0\n1\t"Divine Sword"\t5\n2\t"Kris"\t1\n3\t"Rapier"\t99\nend\n'})
    write(cur, {'Item/Item.txt': '0\n1\t"Absolute Sword"\t5\n2\t"Kris"\t10\n3\t"Rapier"\t20\n4\t"Katana"\t7\nend\n'})
    run('manifest', old, path / 'old.txt')
    run('manifest', mid, path / 'mid.txt')
    out = run('upgrade', cur, vol, path / 'mid.txt', path / 'old.txt')
    check('BASE ' + str(path / 'old.txt') in out, 'la base tenía que ser la de la línea vieja:\n' + out)
    check('CLASH' not in out, 'un cambio de nombre de la versión no es un índice ocupado:\n' + out)
    item = text(vol / 'Item/Item.txt')
    check(item == '0\n1\t"Absolute Sword"\t5\n2\t"Kris"\t10\n3\t"Rapier"\t99\n4\t"Katana"\t7\nend\n', 'desde la línea vieja: lo no editado se actualiza y lo editado queda:\n' + item)

    print('PASS: mu-data upgrade (filas, claves, tablas, archivos enteros, sin base, segunda corrida, índices ocupados, varias bases)')
