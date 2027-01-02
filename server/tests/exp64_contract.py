#!/usr/bin/env python3
"""Contrato estatico de la experiencia 64 bits (protocolo 27).

Confere o contrato cliente <-> servidor <-> DataServer, a migracao do banco,
a ancora da curva no Common.dat, o gap de party sem limite e os limites de
nivel das gates.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent
SRC = ROOT / "Source" / "MuServer"
CLIENT = REPO / "client" / "src"

GS_PROTO_H = (SRC / "GameServer" / "Protocol.h").read_text(encoding="latin-1")
GS_PROTO_CPP = (SRC / "GameServer" / "Protocol.cpp").read_text(encoding="latin-1")
GS_USER_H = (SRC / "GameServer" / "User.h").read_text(encoding="latin-1")
GS_USER_CPP = (SRC / "GameServer" / "User.cpp").read_text(encoding="latin-1")
GS_PARTY_CPP = (SRC / "GameServer" / "Party.cpp").read_text(encoding="latin-1")
GS_SERVER_INFO_H = (SRC / "GameServer" / "ServerInfo.h").read_text(encoding="latin-1")
GS_SERVER_INFO_CPP = (SRC / "GameServer" / "ServerInfo.cpp").read_text(encoding="latin-1")
GS_OBJ_H = (SRC / "GameServer" / "ObjectManager.h").read_text(encoding="latin-1")
GS_OBJ_CPP = (SRC / "GameServer" / "ObjectManager.cpp").read_text(encoding="latin-1")
GS_MINOTAUR_CPP = (SRC / "GameServer" / "MinotaurEvent.cpp").read_text(encoding="latin-1")
GS_DS_H = (SRC / "GameServer" / "DSProtocol.h").read_text(encoding="latin-1")
DS_H = (SRC / "DataServer" / "DataServerProtocol.h").read_text(encoding="latin-1")
DS_CPP = (SRC / "DataServer" / "DataServerProtocol.cpp").read_text(encoding="latin-1")
SQL_FORMAT_CPP = (SRC / "Common" / "SqlFormat.cpp").read_text(encoding="latin-1")
SERVER_VER = (SRC / "Common" / "ProtocolVersion.h").read_text(encoding="latin-1")
CLIENT_VER = (CLIENT / "net" / "Protocol" / "ProtocolVersion.h").read_text(encoding="latin-1")
CLIENT_PROTO_H = (CLIENT / "net" / "Protocol" / "GameServerProtocol.h").read_text(encoding="latin-1")
CLIENT_RECV_CHAR = (CLIENT / "net" / "Recv" / "Recv_Character.cpp").read_text(encoding="latin-1")
CLIENT_RECV_COMBAT = (CLIENT / "net" / "Recv" / "Recv_Combat.cpp").read_text(encoding="latin-1")
CLIENT_EXP_H = (CLIENT / "game" / "core" / "CharacterExperience.h").read_text(encoding="latin-1")
COMMON_DAT = (ROOT / "MuServer" / "GameServer" / "DATA" / "GameServerInfo - Common.dat").read_text(encoding="latin-1")
SQL_CREATE = (ROOT / "MuServer" / "MySQL" / "DB" / "CreateDatabase.sql").read_text(encoding="latin-1")
SQL_MIGRATE = (ROOT / "MuServer" / "MySQL" / "DB" / "Migrate-exp-bigint.sql").read_text(encoding="latin-1")


def check(condition, message):
    if not condition:
        print(f"FAIL: {message}")
        sys.exit(1)


check("#define MU_PROTOCOL_VERSION 27" in SERVER_VER, "servidor nao esta no protocolo 27")
check("constexpr unsigned short MU_PROTOCOL_VERSION = 27;" in CLIENT_VER, "cliente nao esta no protocolo 27")

check("QWORD Experience;" in GS_USER_H and "QWORD NextExperience;" in GS_USER_H,
      "OBJ.Experience/NextExperience nao sao QWORD")
check("extern QWORD gLevelExperience[MAX_CHARACTER_LEVEL + 1];" in GS_USER_H,
      "gLevelExperience nao e QWORD")
check("void gObjSetExperienceTable(double exponent)" in GS_USER_CPP and "m_ExperienceAnchorLevel" in GS_USER_CPP,
      "gObjSetExperienceTable nao usa ExperienceAnchorLevel")
check("gObjCalcExperience" in GS_USER_CPP and "gLevelExperience[level]" in GS_USER_CPP,
      "gObjCalcExperience nao usa o teto configurado")
check("int m_ExperienceAnchorLevel;" in GS_SERVER_INFO_H, "m_ExperienceAnchorLevel ausente em ServerInfo.h")
check('GetPrivateProfileInt(section, "ExperienceAnchorLevel", this->m_MaxCharacterLevel, path)' in GS_SERVER_INFO_CPP,
      "ExperienceAnchorLevel ausente no ServerInfo.cpp")
check("ExperienceAnchorLevel=400" in COMMON_DAT, "ExperienceAnchorLevel ausente no Common.dat")
check("ExperienceExponent=3" in COMMON_DAT, "ExperienceExponent ausente no Common.dat")
check("MaxCharacterLevel=400" in COMMON_DAT, "MaxCharacterLevel default mudou no Common.dat")

for field in ("Experience", "NextExperience"):
    check(re.search(rf"QWORD\s+{field};", GS_PROTO_H), f"servidor: {field} nao e QWORD")
    check(re.search(rf"std::uint64_t\s+{field};", CLIENT_PROTO_H), f"cliente: {field} nao e uint64_t")
for field in ("ViewExperience", "ViewNextExperience"):
    check(len(re.findall(rf"QWORD\s+{field};", GS_PROTO_H)) >= 2, f"servidor: {field} nao e QWORD")
    check(len(re.findall(rf"std::uint64_t\s+{field};", CLIENT_PROTO_H)) >= 2, f"cliente: {field} nao e uint64_t")
check("static_assert(sizeof(VIEW_CHARACTER_STATS) == 152" in GS_PROTO_H,
      "VIEW_CHARACTER_STATS servidor sem assert 152")
check("static_assert(sizeof(PMSG_CHARACTER_INFO_SEND) == 216" in GS_PROTO_H,
      "F3:03 servidor sem assert 216")
check("static_assert(offsetof(PMSG_CHARACTER_INFO_SEND, Stats) == 64" in GS_PROTO_H,
      "F3:03 servidor sem Stats em +64")
check("static_assert(offsetof(PMSG_CHARACTER_INFO_SEND, PKLevel) == 52" in GS_PROTO_H,
      "F3:03 servidor sem PKLevel em +52")
check("static_assert(sizeof(PMSG_LEVEL_UP_SEND) == 208" in GS_PROTO_H,
      "F3:05 servidor sem assert 208")
check("static_assert(sizeof(PMSG_LEVEL_UP_POINT_SEND) == 200" in GS_PROTO_H,
      "F3:06 servidor sem assert 200")
check("static_assert(sizeof(VIEW_CHARACTER_STATS) == 152" in CLIENT_PROTO_H,
      "VIEW_CHARACTER_STATS cliente sem assert 152")
check("static_assert(sizeof(PMSG_CHARACTER_INFO_SEND) == 216" in CLIENT_PROTO_H,
      "F3:03 cliente sem assert 216")
check("static_assert(sizeof(PMSG_LEVEL_UP_SEND) == 208" in CLIENT_PROTO_H,
      "F3:05 cliente sem assert 208")
check("static_assert(sizeof(PMSG_LEVEL_UP_POINT_SEND) == 200" in CLIENT_PROTO_H,
      "F3:06 cliente sem assert 200")
check("static_assert(sizeof(PMSG_CHARACTER_REGEN_SEND) == 40" in CLIENT_PROTO_H,
      "F3:04 cliente sem assert 40")
check("static_assert(sizeof(PMSG_REWARD_EXPERIENCE_SEND) == 32" in CLIENT_PROTO_H,
      "0x9C cliente sem assert 32")
check("void GCMonsterDieSend(int aIndex, int bIndex, QWORD experience" in GS_PROTO_H,
      "GCMonsterDieSend nao usa QWORD")
check("void GCRewardExperienceSend(int aIndex, QWORD experience)" in GS_PROTO_H,
      "GCRewardExperienceSend nao usa QWORD")
check("bool CharacterLevelUp(LPOBJ lpObj, QWORD AddExperience" in GS_OBJ_H,
      "CharacterLevelUp nao usa QWORD")
check('gNotice.GCNoticeSend(lpObj->Index, 3, "%llu"' in GS_OBJ_CPP,
      "avisos de level up nao formatam 64 bits")
check("QWORD need = (lpObj->NextExperience > lpObj->Experience)" in GS_MINOTAUR_CPP,
      "MinotaurEvent trunca a experiencia necessaria em 32 bits")

for header, name in ((GS_DS_H, "GameServer/DSProtocol.h"), (DS_H, "DataServer/DataServerProtocol.h")):
    check(len(re.findall(r"QWORD\s+Experience;", header)) == 2,
          f"{name}: Experience/Next do DS nao sao QWORD")
check('(QWORD)gQueryManager.GetAsInteger64("Experience")' in DS_CPP,
      "DataServer nao le Experience com 64 bits")
check("Experience=%llu" in DS_CPP and DS_CPP.count("(unsigned long long)lpMsg->Experience") >= 2,
      "DataServer nao grava Experience com %llu")
check("spec == 'l' && p[1] == 'l' && p[2] == 'u'" in SQL_FORMAT_CPP and
      "va_arg(args, unsigned long long)" in SQL_FORMAT_CPP,
      "SqlFormat nao aceita %llu (a query de save nao seria armada)")
check("`Experience` BIGINT UNSIGNED" in SQL_CREATE, "CreateDatabase.sql nao usa BIGINT UNSIGNED")
check("BIGINT UNSIGNED" in SQL_MIGRATE and "information_schema.COLUMNS" in SQL_MIGRATE,
      "migracao de Experience nao e idempotente BIGINT UNSIGNED")
check("ZERO_BLOB" not in SQL_MIGRATE, "marcador invalido na migracao")

check("gServerInfo.m_PartyLevelDifference >= 0" in GS_PARTY_CPP,
      "Party.cpp nao trata valor negativo como sem limite")
check("m_PartyLevelDifference = GetPrivateProfileInt" in GS_SERVER_INFO_CPP,
      "PartyLevelDifference ausente no ServerInfo.cpp")
check("-1 = no limit" in COMMON_DAT, "comentario de PartyLevelDifference sem opcao -1")

for gates in (ROOT / "MuServer" / "Data" / "Maps").rglob("Gates.toml"):
    text = gates.read_text(encoding="latin-1")
    for line in text.splitlines():
        if "level = [" in line:
            check(", 400]" not in line, f"{gates.name}: limite legado 400 ainda presente: {line.strip()}")

check("AsCharacter(heroPtr)->PK = Msg[52];" in CLIENT_RECV_CHAR, "F3:03 nao le PKLevel no offset 52")
check("AsCharacter(heroPtr)->CtlCode = Msg[53];" in CLIENT_RECV_CHAR, "F3:03 nao le CtlCode no offset 53")
check("AsCharacter(heroPtr)->PK = Msg[44];" not in CLIENT_RECV_CHAR, "F3:03 ainda usa offset antigo 44 para PK")
check("AsCharacter(heroPtr)->CtlCode = Msg[45];" not in CLIENT_RECV_CHAR, "F3:03 ainda usa offset antigo 45 para CtlCode")
check("CharacterExperience::Set" in CLIENT_RECV_CHAR, "cliente nao usa CharacterExperience::Set no recv")
check("CharacterExperience::SetCurrent" in CLIENT_RECV_CHAR, "cliente nao usa CharacterExperience::SetCurrent no F3:04")
check("Size >= 32" in CLIENT_RECV_COMBAT, "0x9C nao le os View* QWORD")
check("LoadU64" in CLIENT_EXP_H, "CharacterExperience.h sem leitura 64 bits")
check("CharacterExperience" in (CLIENT / "render" / "HUD_Pass1.cpp").read_text(encoding="latin-1"),
      "HUD_Pass1 nao usa CharacterExperience")
check("CharacterExperience" in (CLIENT / "render" / "HUD_Pass2.cpp").read_text(encoding="latin-1"),
      "HUD_Pass2 nao usa CharacterExperience")
check("CharacterExperience" in (CLIENT / "render" / "HUD_Pass6.cpp").read_text(encoding="latin-1"),
      "HUD_Pass6 nao usa CharacterExperience")
check("src/game/core/CharacterExperience.h" in (REPO / "client" / "CMakeLists.txt").read_text(encoding="latin-1"),
      "CharacterExperience.h fora do CMakeLists.txt")

print("PASS: contrato experiencia 64 bits (protocolo 27, servidor, cliente, banco, gates e gap)")
