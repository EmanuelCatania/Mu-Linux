"""Columnas con nombre al final de una fila (DL=1, ReqLead=30).

Compila CReadScript::TakeNamedColumn tal como está en Common/ReadScript.cpp y
comprueba que encuentra la columna sin importar las mayúsculas, que la saca de
la línea (para que las columnas posicionales que siguen se lean igual) y que no
la confunde con texto entre comillas ni con el final de otra palabra.
"""
from pathlib import Path
import os
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root/'Source/MuServer/Common/ReadScript.cpp').read_text(encoding='utf-8', errors='replace')
start = source.index('bool CReadScript::TakeNamedColumn')
depth = 0
end = None
for i in range(source.index('{', start), len(source)):
    if source[i] == '{':
        depth += 1
    elif source[i] == '}':
        depth -= 1
        if depth == 0:
            end = i + 1
            break
function = re.sub(r'CReadScript::', '', source[start:end])

code = r'''
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
FUNCTION
static int failures = 0;
static void Check(const char* line, const char* name, bool found, int value, const char* rest)
{
    char buffer[256];
    std::strcpy(buffer, line);
    int got = -1;
    const bool ok = TakeNamedColumn(buffer, name, &got);
    // Lo que queda, sin los espacios de más.
    char packed[256]; int n = 0; bool space = false;
    for (const char* p = buffer; *p; ++p) {
        if (*p == ' ' || *p == '\t') { space = n > 0; continue; }
        if (space) packed[n++] = ' ';
        space = false; packed[n++] = *p;
    }
    packed[n] = 0;
    if (ok != found || (found && got != value) || std::strcmp(packed, rest) != 0) {
        std::printf("FAIL: [%s] %s -> found=%d value=%d rest=[%s]\n", line, name, ok, got, packed);
        ++failures;
    }
}
int main()
{
    Check("1 1 1 1 DL=1 ReqLead=30", "DL", true, 1, "1 1 1 1 ReqLead=30");
    Check("1 1 1 1 DL=1 ReqLead=30", "ReqLead", true, 30, "1 1 1 1 DL=1");
    Check("1 1 1 1 dl=2", "DL", true, 2, "1 1 1 1");
    Check("0 0 0 0\tDL=1\t7 8 9", "DL", true, 1, "0 0 0 0 7 8 9");
    Check("DL=1 3 4", "DL", true, 1, "3 4");
    Check("1 1 1 1", "DL", false, 0, "1 1 1 1");
    Check("1 1 1 1 \"DL=1\"", "DL", false, 0, "1 1 1 1 \"DL=1\"");
    Check("1 1 1 1 XDL=1", "DL", false, 0, "1 1 1 1 XDL=1");
    Check("1 1 1 1 DLX=1", "DL", false, 0, "1 1 1 1 DLX=1");
    Check("1 1 1 1 ReqLead=185 DL=1", "ReqLead", true, 185, "1 1 1 1 DL=1");
    if (failures) return 1;
    std::puts("PASS: columnas con nombre (DL=, ReqLead=)");
    return 0;
}
'''.replace('FUNCTION', function)

with tempfile.TemporaryDirectory(prefix='mu-named-columns-') as temp:
    path = Path(temp)
    (path/'main.cpp').write_text(code, encoding='utf-8')
    if os.name == 'nt':
        (path/'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.21)\nproject(NamedColumns LANGUAGES CXX)\nadd_executable(named_test main.cpp)\ntarget_compile_features(named_test PRIVATE cxx_std_17)\ntarget_compile_definitions(named_test PRIVATE _CRT_SECURE_NO_WARNINGS)\n', encoding='utf-8')
        subprocess.run(['cmake', '-S', temp, '-B', str(path/'build'), '-G', 'Visual Studio 17 2022'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(['cmake', '--build', str(path/'build'), '--config', 'Release'], check=True, stdout=subprocess.DEVNULL)
        binary = path/'build/Release/named_test.exe'
    else:
        binary = path/'named_test'
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', str(path/'main.cpp'), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
