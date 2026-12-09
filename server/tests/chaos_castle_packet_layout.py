"""Comprueba los paquetes de Chaos Castle (0.98) contra la declaración real del servidor.

C1:AF:01 (entrar, los dos sentidos), C1:AF:02 (caída a un hueco), C1:91 tipo 4
(tiempo restante) y C1:93 con flag 0xFE (puntaje).  El cliente los lee byte a
byte con estos mismos offsets (doc-port/chaos-castle-0.98-plan.md).
"""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--architecture', default='Win32', choices=['Win32', 'x64'])
args = parser.parse_args()
header = (root/'Source/MuServer/GameServer/ChaosCastle.h').read_text(encoding='utf-8')
start = header.index('#pragma pack(push, 1)')
end = header.index('#pragma pack(pop)', start)+len('#pragma pack(pop)')
code = r'''
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
using BYTE=std::uint8_t; using WORD=std::uint16_t; using DWORD=std::uint32_t;
#define CHARACTER_NAME_SIZE 40
#define MAKEWORD(l,h) ((WORD)(((BYTE)(l))|(((WORD)((BYTE)(h)))<<8)))
#pragma pack(push, 1)
struct PBMSG_HEAD { BYTE type,size,head; };
struct PSBMSG_HEAD { BYTE type,size,head,subh; };
#pragma pack(pop)
DECLARATION
static_assert(sizeof(PMSG_CHAOS_CASTLE_ENTER_RECV)==6);
static_assert(offsetof(PMSG_CHAOS_CASTLE_ENTER_RECV,level)==4);
static_assert(offsetof(PMSG_CHAOS_CASTLE_ENTER_RECV,slot)==5);
static_assert(sizeof(PMSG_CHAOS_CASTLE_POSITION_RECV)==6);
static_assert(offsetof(PMSG_CHAOS_CASTLE_POSITION_RECV,x)==4);
static_assert(offsetof(PMSG_CHAOS_CASTLE_POSITION_RECV,y)==5);
static_assert(sizeof(PMSG_CHAOS_CASTLE_ENTER_SEND)==5);
static_assert(offsetof(PMSG_CHAOS_CASTLE_ENTER_SEND,result)==4);
static_assert(sizeof(PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND)==7);
static_assert(offsetof(PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND,EventType)==3);
static_assert(offsetof(PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND,RemainTimeH)==4);
static_assert(offsetof(PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND,EnteredUser)==5);
static_assert(offsetof(PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND,RemainTimeL)==6);
static_assert(sizeof(PMSG_CHAOS_CASTLE_SCORE_SEND)==57);
static_assert(offsetof(PMSG_CHAOS_CASTLE_SCORE_SEND,type)==3);
static_assert(offsetof(PMSG_CHAOS_CASTLE_SCORE_SEND,flag)==4);
static_assert(offsetof(PMSG_CHAOS_CASTLE_SCORE_SEND,name)==5);
static_assert(offsetof(PMSG_CHAOS_CASTLE_SCORE_SEND,MonsterKillCount)==45);
static_assert(offsetof(PMSG_CHAOS_CASTLE_SCORE_SEND,RewardExperience)==49);
static_assert(offsetof(PMSG_CHAOS_CASTLE_SCORE_SEND,UserKillCount)==53);
int main() {
 for(unsigned minutes=0;minutes<65536;++minutes) {
  BYTE wire[7]={0xC1,7,0x91,4,BYTE(minutes>>8),BYTE(minutes*7),BYTE(minutes)};
  PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND msg;
  std::memcpy(&msg,wire,7);
  if(MAKEWORD(msg.RemainTimeL,msg.RemainTimeH)!=minutes || msg.EnteredUser!=wire[5] || msg.EventType!=4)return 1;
 }
 BYTE enter[6]={0xC1,6,0xAF,1,3,47};
 PMSG_CHAOS_CASTLE_ENTER_RECV request;
 std::memcpy(&request,enter,6);
 if(request.level!=3 || request.slot!=47)return 2;
 std::puts("PASS: C1:AF:01/02, C1:91 tipo 4 (65536 minutos) y C1:93 de Chaos Castle");
}
'''.replace('DECLARATION', header[start:end])
with tempfile.TemporaryDirectory(prefix='mu-cc-layout-') as temp:
    path=Path(temp); source=path/'main.cpp'; source.write_text(code,encoding='utf-8')
    if os.name=='nt':
        (path/'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.21)\nproject(ChaosCastleLayout LANGUAGES CXX)\nadd_executable(cc_test main.cpp)\ntarget_compile_features(cc_test PRIVATE cxx_std_17)\n',encoding='utf-8')
        subprocess.run(['cmake','-S',temp,'-B',str(path/'build'),'-G','Visual Studio 17 2022','-A',args.architecture],check=True)
        subprocess.run(['cmake','--build',str(path/'build'),'--config','Release'],check=True)
        binary=path/'build/Release/cc_test.exe'
    else:
        binary=path/'cc_test'
        subprocess.run([os.environ.get('CXX','c++'),'-std=c++17',str(source),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
