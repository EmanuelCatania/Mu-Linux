#!/usr/bin/env python3
"""0.99: gremios a la vista (C2:65, C1:66 y C2:67), del server al cliente.

Compila las funciones reales de los dos lados: GuildViewportWriter y
CGViewportGuildInfoRecv (Viewport.cpp del server) arman los paquetes, y
NetRecv_65/66/67 (Recv_Guild.cpp) los leen.  Son dobles el envío, los objetos
del server, la búsqueda de entidades y el recorte de texto.
"""
import argparse
from pathlib import Path
import re
import tempfile
from GatePointer import PREAMBLE
from SceneObjectPointer import ROOT, build_and_run, function, read_source

SERVER = ROOT.parent / "server/Source/MuServer"


def server(path):
    return (SERVER / path).read_text(encoding="utf-8")


def block(source, start):
    first = source.index(start)
    brace = source.index("{", first)
    end, depth = brace + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[first:end]


TYPES = r'''
#include <algorithm>
#include <map>
#include <vector>
#include <cstddef>
#include <string>
#ifndef _WIN32
using WORD=std::uint16_t;
#endif
struct OBJECT{BYTE Live;BYTE opaque[443];};
struct CHARACTER{OBJECT Object;short GuildMarkIndex;BYTE GuildTeam;BYTE PK;BYTE rest[468];};
static_assert(sizeof(CHARACTER)==CHARACTER_STRIDE);
#define Require(ok) do{if(!(ok)){std::fprintf(stderr,"linea %d: %s\n",__LINE__,#ok);std::exit(1);}}while(0)
CHARACTER characters[400];
std::uintptr_t CharactersClient=reinterpret_cast<std::uintptr_t>(characters);
char* Hero=nullptr;
CHARACTER* AsCharacter(void* p){return static_cast<CHARACTER*>(p);}
WORD entityKeys[400];
int FindCharacterIndex(int key){for(int i=0;i<400;++i)if(entityKeys[i]==key)return i;return 400;}
constexpr int kGuildMarkRecordCount=1000;
int EnableGuildWar=0,GuildWarIndex=-1;char GuildWarName[33];
char DAT_07e919bc[0x13C30];
void NetLog(const char*,...){}
namespace TextEngine{void CopyTruncated(char* out,std::size_t n,const char* s){std::snprintf(out,n,"%s",s);}}
namespace NetText{constexpr std::size_t GuildNameSize=32;
 void FromServer(char* out,std::size_t n,const void* s,std::size_t len){std::string t(static_cast<const char*>(s),len);t=t.c_str();std::snprintf(out,n,"%s",t.c_str());}}
DWORD ticks=1000;
namespace Platform{struct Timer{DWORD Ticks(){return ticks;}}timer;Timer& GetTimer(){return timer;}}
std::vector<std::vector<BYTE>> asked,sent;
struct Net{void SendC1(BYTE* p,int n){asked.emplace_back(p,p+n);}}gNetwork;
constexpr int kEntities=400;
'''

SERVER_TYPES = r'''
#define SET_NUMBERHB(x) ((BYTE)((DWORD)(x)>>8))
#define SET_NUMBERLB(x) ((BYTE)((DWORD)(x)&0xFF))
#define MAX_VIEWPORT 75
#define GUILD_NAME_SIZE 32
enum{VIEWPORT_NONE,VIEWPORT_SEND,VIEWPORT_WAIT};
enum{OBJECT_USER=1};
struct GUILD_INFO{int Number;char Name[33];BYTE Mark[32];int Union;int Rival;char UnionName[33];std::vector<std::string> UnionGuilds;};
struct VP{int state,type,index;};
struct OBJECTSTRUCT{int Index;GUILD_INFO* Guild;int GuildStatus;VP VpPlayer[MAX_VIEWPORT];};
using LPOBJ=OBJECTSTRUCT*;
OBJECTSTRUCT gObj[1000];
bool OBJECT_RANGE(int i){return i>=0&&i<1000;}
int gObjIsConnectedGP(int){return 1;}
void DataSend(int,BYTE* p,int n){sent.emplace_back(p,p+n);}
'''

MAIN = r'''
GUILD_INFO A,B,C,D;
void Guild(GUILD_INFO& g,int number,const char* name,int mark){g=GUILD_INFO();g.Number=number;std::strcpy(g.Name,name);for(int i=0;i<32;++i)g.Mark[i]=BYTE(mark+i);}
void Deliver(){auto packets=sent;sent.clear();for(auto& p:packets){
    const int size=p[0]==0xC2?(p[1]<<8)|p[2]:p[1];const BYTE head=p[0]==0xC2?p[3]:p[2];Require(size==int(p.size()));
    if(head==0x65)NetRecv_65(p.data(),size,p[0],0,false);else if(head==0x66)NetRecv_66(p.data(),size,p[0],0,false);
    else if(head==0x67)NetRecv_67(p.data(),size,p[0],0,false);else{Require(head==0x68);NetRecv_68(p.data(),size,p[0],0,false);}}}
void Answer(){auto requests=asked;asked.clear();for(auto& r:requests){Require(r.size()==8&&r[0]==0xC1&&r[1]==8&&r[2]==0x66);
    PMSG_VIEWPORT_GUILD_INFO_RECV m;std::memcpy(&m,r.data(),8);gViewport.CGViewportGuildInfoRecv(&m,100);}}
void Place(int slot,int index,GUILD_INFO* guild,int status){auto& o=gObj[index];o.Index=index;o.Guild=guild;o.GuildStatus=status;
    entityKeys[slot]=WORD(index);characters[slot].Object.Live=1;characters[slot].GuildMarkIndex=-1;}
int main(){
    for(auto& k:entityKeys)k=0xFFFF;GuildMark_ResetTable();
    // Números de más de 16 bits: en el 0x5A / 0x5B se recortaban.
    Guild(A,70001,"Alfa",1);Guild(B,70002,"Beta",40);Guild(C,4465,"Gama",80);Guild(D,9,"Delta",120);
    A.Union=B.Union=B.Number;std::strcpy(A.UnionName,"Beta");std::strcpy(B.UnionName,"Beta");A.UnionGuilds=B.UnionGuilds={"Beta","Alfa"};
    A.Rival=B.Rival=C.Number;C.Rival=B.Number;
    LPOBJ viewer=&gObj[100];Place(0,100,&A,128);Hero=reinterpret_cast<char*>(&characters[0]);
    int slot=1;auto see=[&](GUILD_INFO* g,int status){const int index=299+slot;Place(slot,index,g,status);viewer->VpPlayer[slot-1]={VIEWPORT_SEND,OBJECT_USER,index};++slot;};
    for(int i=0;i<20;++i)see(&B,i==0?128:0);for(int i=0;i<3;++i)see(&C,32);see(nullptr,-1);see(&A,0);
    gViewport.GCViewportGuildSend(100,viewer);gViewport.GCViewportGuildSend(100);
    Require(sent.size()==6&&sent[0].size()==5+9&&sent[1].size()==5+39&&sent[2].size()==37+2*32&&sent[3].size()==5+24*9&&sent[4].size()==5+21*39&&sent[5].size()==37+2*32);
    Deliver();Require(s_UnionGuilds.size()==1&&s_UnionGuilds["Beta"]==A.UnionGuilds);
    // Un pedido por gremio, no por jugador.
    Require(asked.size()==3);for(int i=0;i<slot;++i)Require(characters[i].GuildMarkIndex==-1);
    Answer();Require(sent.size()==3&&sent[0].size()==105);Deliver();Require(asked.empty());
    auto check=[&](int s,const char* name,const char* alliance,const GUILD_INFO& g,int status,int relation,int team){
        const int row=characters[s].GuildMarkIndex;Require(row>=0&&s_GuildRecordKey[row]==g.Number);
        Require(!std::strcmp(s_GuildMarkName[row],name)&&!std::strcmp(s_UnionName[row],alliance));
        for(int i=0;i<64;++i)Require(GuildMark_Record(row)[9+i]==((i&1)?g.Mark[i/2]&15:g.Mark[i/2]>>4));
        Require(s_EntityStatus[s]==status&&s_EntityRelation[s]==relation&&characters[s].GuildTeam==team);};
    check(0,"Alfa","Beta",A,128,1,1);check(1,"Beta","Beta",B,128,1|4,0);check(2,"Beta","Beta",B,0,1|4,0);
    check(21,"Gama","",C,32,2,0);Require(characters[24].GuildMarkIndex==-1);
    check(25,"Alfa","Beta",A,0,1,1);   // compañero que se completó antes o después que el héroe
    // El gremio conocido no se vuelve a pedir, aunque entre otro jugador.
    Place(30,500,&C,0);gViewport.GCViewportGuildSend(100,&gObj[500]);Deliver();Require(asked.empty());check(30,"Gama","",C,0,2,0);
    // El 0x5C no trae el número: la fila lo conserva.
    BYTE name[32]="Alfa";const int rowA=characters[0].GuildMarkIndex;Require(GuildMark_UpsertRecord(-1,name,A.Mark)==rowA&&s_GuildRecordKey[rowA]==70001);
    // Cambia un cargo y una relación con todos ya a la vista: el refresco los manda, y no a los que recién entran.
    for(int i=0;i<slot-1;++i)viewer->VpPlayer[i].state=VIEWPORT_WAIT;
    viewer->VpPlayer[1].state=VIEWPORT_SEND;gObj[302].GuildStatus=64;gObj[301].GuildStatus=32;
    gViewport.GCViewportGuildSend(100);Require(sent.size()==3&&sent[0].size()==5+9);sent.clear();A.UnionGuilds=B.UnionGuilds={"Beta","Alfa","Delta"};
    gViewport.GCViewportGuildRefresh(100);Require(sent.size()==3&&sent[0].size()==5+23*9);Deliver();Require(s_UnionGuilds["Beta"]==A.UnionGuilds);Require(asked.empty());
    check(3,"Beta","Beta",B,64,1|4,0);check(2,"Beta","Beta",B,0,1|4,0);
    gObj[302].GuildStatus=gObj[301].GuildStatus=0;viewer->VpPlayer[1].state=VIEWPORT_WAIT;gViewport.GCViewportGuildRefresh(100);Deliver();
    // Se disuelve la alianza mientras Beta no está a la vista: el 0x65 siguiente la quita.
    A.Union=B.Union=0;A.UnionName[0]=B.UnionName[0]=0;
    gViewport.GCViewportGuildSend(100,&gObj[301]);Require(sent.size()==1);Deliver();check(2,"Beta","",B,0,0,0);
    // Alianza nueva sobre un gremio ya conocido: alcanza con el 0x67.
    C.Union=C.Number;std::strcpy(C.UnionName,"Gama");gViewport.GCViewportGuildSend(100,&gObj[500]);Require(sent.size()==3);Deliver();check(30,"Gama","Gama",C,0,2|4&4,0);
    // Un gremio que no está a la vista no se contesta; el pedido se repite a los 10 s.
    Place(31,501,&D,0);gViewport.GCViewportGuildSend(100,&gObj[501]);auto packet=sent[0];Deliver();Require(asked.size()==1);Answer();Require(sent.empty());
    sent.push_back(packet);Deliver();Require(asked.empty());ticks+=10001;sent.push_back(packet);Deliver();Require(asked.size()==1);
    viewer->VpPlayer[70]={VIEWPORT_WAIT,OBJECT_USER,501};Answer();Deliver();check(31,"Delta","",D,0,0,0);
    // Entidad que todavía no existe en el cliente: se pide igual, sin tocar a nadie.
    GuildMark_ResetTable();GuildMark_ResetRequests();gObj[600].Index=600;gObj[600].Guild=&D;gViewport.GCViewportGuildSend(100,&gObj[600]);Deliver();Require(asked.size()==1);asked.clear();
    // Paquetes cortados.
    std::vector<BYTE> bad{0xC2,0,20,0x65,2,1,2,3,4,5,6,7,8,9,1,2,3,4,5,6};NetRecv_65(bad.data(),20,0xC2,0,false);bad[3]=0x67;NetRecv_67(bad.data(),20,0xC2,0,false);NetRecv_68(bad.data(),20,0xC2,0,false);NetRecv_66(bad.data(),20,0xC1,0,false);Require(asked.empty());
    // Viewport lleno: 75 jugadores con alianza.
    for(int i=0;i<MAX_VIEWPORT;++i)viewer->VpPlayer[i]={VIEWPORT_SEND,OBJECT_USER,300};C.Union=B.Union=B.Number;gViewport.GCViewportGuildSend(100);
    Require(sent.size()==3&&sent[0].size()==5+75*9&&sent[1].size()==5+75*39);Deliver();
    std::puts("Gremios a la vista: C2:65, C1:66 y C2:67 del server al cliente, un pedido por gremio");
}
'''


def harness():
    client = read_source("src/net/Recv/Recv_Guild.cpp")
    window = read_source("src/ui/GuildWindow.cpp")
    proto = read_source("src/net/Protocol/GameServerProtocol.h")
    base = read_source("src/net/Protocol/ProtocolBase.h").replace("#pragma once", "")
    viewport_h, viewport = server("GameServer/Viewport.h"), server("GameServer/Viewport.cpp")
    union_h, union = server("GameServer/GuildUnion.h"), server("GameServer/GuildUnion.cpp")
    defines = server("Common/ProtocolDefines.h")
    out = PREAMBLE.split("char DAT_00559bb4", 1)[0] + "\n" + base + TYPES
    # Cliente
    out += "namespace Proto{\n" + block(proto, "struct PMSG_GUILD_INFO_RECV") + ";\n"
    out += "#pragma pack(push,1)\n" + "".join(block(proto, "struct " + n) + ";\n" for n in (
        "PMSG_VIEWPORT_GUILD ", "PMSG_VIEWPORT_UNION ", "PMSG_GUILD_VIEWPORT_SEND ")) + "#pragma pack(pop)\n}\n"
    for name in ("s_UnionName", "s_EntityStatus", "s_EntityRelation"):
        out += re.search(r"^(?:char|BYTE) " + name + r"[^;]+;", window, re.M).group() + "\n"
    out += re.search(r"^std::map<[^\n]+ s_UnionGuilds;", window, re.M).group() + "\n"
    out += "namespace GuildWindow{\n" + function(window, "SetUnionName") + function(window, "SetUnionGuilds") + function(window, "SetEntity") + "}\n"
    out += re.search(r"^int  s_GuildRecordKey[^;]+;", client, re.M).group() + "\n"
    out += re.search(r"^static char s_GuildMarkName[^;]+;", client, re.M).group() + "\n"
    state = client[client.index("static WORD  s_GuildPendingEntity"):client.index("// Lo pedido y lo pendiente")]
    out += state
    for name in ("GuildMark_Record", "GuildMark_UpsertRecord", "GuildMark_FindRecordByKey", "GuildMark_FindRecordByName",
                 "GuildWar_UpdateEntityRelation", "GuildWar_RefreshEntityRelations", "GuildMark_ResetRequests",
                 "GuildMark_ResetTable", "GuildMark_ForgetAsked", "GuildMark_AskInfo", "GuildMark_Pending",
                 "GuildMark_CompletePending", "GuildMark_AssociateEntity", "NetRecv_66", "NetRecv_67", "NetRecv_68"):
        out += function(client, name) + "\n"
    out += block(client, "void NetRecv_65(") + "\n"      # la de la 0.99; las otras líneas tienen la suya
    # Server
    out += SERVER_TYPES + re.sub(r'#pragma once|#include "[^"]+"', "", server("Common/TextField.h"))
    out += "".join(block(defines, "struct " + n) + ";\n" for n in ("PBMSG_HEAD", "PWMSG_HEAD"))
    out += block(viewport_h, "struct PMSG_VIEWPORT_SEND") + ";\n" + block(viewport_h, "struct PMSG_VIEWPORT_GUILD_INFO_RECV") + ";\n"
    first = viewport_h.index("#pragma pack(push, 1)\nstruct PMSG_VIEWPORT_GUILD ")
    out += viewport_h[first:viewport_h.index("#else", first)]
    out += block(union_h, "enum eGuildRelation\n") + ";\n"
    out += "struct CGuildUnion{int Relation(GUILD_INFO*,GUILD_INFO*);}gGuildUnion;\n"
    out += block(union, re.search(r"[^\n]*\bUnionKey\([^\n]*\)\n", union).group()) + "\n" + block(union, "int CGuildUnion::Relation(")
    out += "\nstruct CViewport{void CGViewportGuildInfoRecv(PMSG_VIEWPORT_GUILD_INFO_RECV*,int);void GCViewportGuildSend(int);void GCViewportGuildSend(int,LPOBJ);void GCViewportGuildRefresh(int);}gViewport;\n"
    out += block(viewport, "struct GuildViewportWriter") + ";\n"
    for start in ("void CViewport::GCViewportGuildSend(int aIndex)\n", "void CViewport::GCViewportGuildSend(int aIndex, LPOBJ",
                  "void CViewport::GCViewportGuildRefresh(", "void CViewport::CGViewportGuildInfoRecv("):
        out += block(viewport, start) + "\n"
    return out + MAIN


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mu-guild-viewport-") as temp:
        print(build_and_run(Path(temp) / "current", harness(), args), end="")


if __name__ == "__main__":
    main()
