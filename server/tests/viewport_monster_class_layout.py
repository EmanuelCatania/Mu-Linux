"""Comprueba que la clase de monstruo viaja en 16 bits en los viewports.

Compila las declaraciones reales de PMSG_VIEWPORT_MONSTER (C2:13),
PMSG_VIEWPORT_SUMMON (C2:1F) y PMSG_VIEWPORT_CHANGE (C2:45) y verifica el
tamaño de cada entrada, el lugar de la clase y que el cliente la lee igual
(byte bajo donde estaba el byte único, byte alto donde había relleno).
"""
import argparse
from pathlib import Path
import os
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--architecture', default='x64', choices=['Win32', 'x64'])
args = parser.parse_args()
header = (root/'Source/MuServer/GameServer/Viewport.h').read_text(encoding='utf-8')
structs = ''.join(re.search(r'struct %s\s*\{.*?\};' % name, header, re.S).group() + '\n'
                  for name in ('PMSG_VIEWPORT_MONSTER', 'PMSG_VIEWPORT_SUMMON', 'PMSG_VIEWPORT_CHANGE'))
name_size = None
for candidate in root.glob('Source/MuServer/**/*.h'):
    match = re.search(r'#define\s+CHARACTER_NAME_SIZE\s+(\d+)', candidate.read_text(encoding='utf-8', errors='replace'))
    if match:
        name_size = int(match.group(1))
        break
if name_size is None:
    raise SystemExit('No se encontró CHARACTER_NAME_SIZE')
code = r'''
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
using BYTE=std::uint8_t; using WORD=std::uint16_t;
#define CHARACTER_NAME_SIZE @NAME@
DECLARATION
static_assert(sizeof(PMSG_VIEWPORT_MONSTER)==12);
static_assert(offsetof(PMSG_VIEWPORT_MONSTER,type)==2 && offsetof(PMSG_VIEWPORT_MONSTER,ViewSkillState)==4);
static_assert(offsetof(PMSG_VIEWPORT_MONSTER,x)==6 && offsetof(PMSG_VIEWPORT_MONSTER,rateHP)==11);
static_assert(sizeof(PMSG_VIEWPORT_SUMMON)==12+CHARACTER_NAME_SIZE);
static_assert(offsetof(PMSG_VIEWPORT_SUMMON,type)==2 && offsetof(PMSG_VIEWPORT_SUMMON,ViewSkillState)==4);
static_assert(offsetof(PMSG_VIEWPORT_SUMMON,x)==6 && offsetof(PMSG_VIEWPORT_SUMMON,name)==11);
static_assert(sizeof(PMSG_VIEWPORT_CHANGE)==22+CHARACTER_NAME_SIZE);
static_assert(offsetof(PMSG_VIEWPORT_CHANGE,skin)==4 && offsetof(PMSG_VIEWPORT_CHANGE,ViewSkillState)==6);
static_assert(offsetof(PMSG_VIEWPORT_CHANGE,name)==8 && offsetof(PMSG_VIEWPORT_CHANGE,tx)==8+CHARACTER_NAME_SIZE);
int main() {
 for(unsigned value=0;value<65536;++value) {
  PMSG_VIEWPORT_MONSTER monster; std::memset(&monster,0xA5,sizeof(monster)); monster.type=WORD(value);
  PMSG_VIEWPORT_SUMMON summon; std::memset(&summon,0xA5,sizeof(summon)); summon.type=WORD(value);
  PMSG_VIEWPORT_CHANGE change; std::memset(&change,0xA5,sizeof(change)); change.skin=WORD(value);
  const BYTE* m=reinterpret_cast<const BYTE*>(&monster);
  const BYTE* s=reinterpret_cast<const BYTE*>(&summon);
  const BYTE* c=reinterpret_cast<const BYTE*>(&change);
  // Lo que hace el cliente (Recv_Viewport.cpp): e[2] | e[3] << 8, y e[4] | e[5] << 8.
  if(unsigned(m[2]|(m[3]<<8))!=value || unsigned(s[2]|(s[3]<<8))!=value || unsigned(c[4]|(c[5]<<8))!=value)return 1;
  // El byte bajo quedó donde estaba la clase de un byte.
  if(m[2]!=BYTE(value) || s[2]!=BYTE(value) || c[4]!=BYTE(value))return 1;
 }
 std::puts("PASS: 65536 clases de monstruo en C2:13, C2:1F y C2:45");
}
'''.replace('DECLARATION', structs).replace('@NAME@', str(name_size))
with tempfile.TemporaryDirectory(prefix='mu-viewport-class-') as temp:
    path=Path(temp); source=path/'main.cpp'; source.write_text(code,encoding='utf-8')
    if os.name=='nt':
        (path/'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.21)\nproject(ViewportClass LANGUAGES CXX)\nadd_executable(viewport_test main.cpp)\ntarget_compile_features(viewport_test PRIVATE cxx_std_17)\n',encoding='utf-8')
        subprocess.run(['cmake','-S',temp,'-B',str(path/'build'),'-G','Visual Studio 17 2022','-A',args.architecture],check=True)
        subprocess.run(['cmake','--build',str(path/'build'),'--config','Release'],check=True)
        binary=path/'build/Release/viewport_test.exe'
    else:
        binary=path/'viewport_test'
        subprocess.run([os.environ.get('CXX','c++'),'-std=c++17',str(source),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
