#include "stdafx.h"
#include "render/text/TextCore.h"
#include "functions.h"
#include "globals.h"

#include <cstdio>
#include <cstring>

// Nivel (+N) del item que pide cada entrada de cada quest; 0xFF = cualquiera.
// El quest.bmd del 0.97k no lo trae; el de la 0.97.12 en adelante sí.
unsigned char g_QuestItemLevel[200][16];
// true si se cargó el quest.bmd de la 0.97.12 (ver CheckRequestCondition).
bool g_QuestFormat098 = false;

namespace {
// DESVIACION (0.98): el quest.bmd de la 0.97.12 tiene registros de 0x2A8
// bytes (5.2 QUEST_ATTRIBUTE): cada entrada de item suma el nivel del item y
// la clase del Dark Lord (20 bytes en vez de 18) y cada condición suma la
// fuerza pedida (20 bytes en vez de 16).  Se lo pasa al layout del 0.97k
// (0x248) para no mover ningún offset de CSQuest, y el nivel queda aparte.
//   entrada 0.97.12: vivo, tipo, sección, índice, NIVEL, cantidad, pedido, 5 clases, 4 textos
//   entrada 0.97k:   vivo, tipo, sección, índice, cantidad, pedido, 4 clases, 4 textos
//   condición 0.97.12: vivo, tipo, quest, min, max, FUERZA, (2), zen, texto, (2)
//   condición 0.97k:   vivo, tipo, quest, min, max, zen, texto, (2)
constexpr int QUEST_RECORD_097 = 0x248;
constexpr int QUEST_RECORD_098 = 0x2A8;

void ConvertQuestRecord098(const unsigned char* in, unsigned char* out, unsigned char* levels)
{
    memset(out, 0, QUEST_RECORD_097);
    memcpy(out, in, 0x26);                                   // cantidades, NPC y nombre
    for (int i = 0; i < 16; ++i) {
        const unsigned char* e = in + 0x26 + 20 * i;
        unsigned char* o = out + 0x26 + 18 * i;
        o[0] = e[0]; o[1] = e[1]; o[2] = e[2]; o[3] = e[3];
        o[4] = e[5];                                         // cantidad
        o[5] = e[6];                                         // pedido
        // DW, DK, FE, MG.  El de la 0.97.12 pone 2 cuando hace falta la
        // segunda clase (5.2 compara >= 1); el 0.97k sólo acepta 1.  Lo de la
        // segunda clase lo decide el server (Quest.txt).
        for (int c = 0; c < 4; ++c) o[6 + c] = e[7 + c] != 0 ? 1 : 0;
        memcpy(o + 10, e + 12, 8);                           // textos
        levels[i] = (e[0] != 0 && e[1] == 1) ? e[4] : 0xFF;
    }
    for (int k = 0; k < 16; ++k) {
        const unsigned char* c = in + 0x168 + 20 * k;
        unsigned char* o = out + 0x148 + 16 * k;
        memcpy(o, c, 8);                                     // vivo, tipo, quest, min, max
        memcpy(o + 8, c + 12, 4);                            // zen
        memcpy(o + 12, c + 16, 2);                           // texto
    }
}
}

// true si el archivo es el quest.bmd de la 0.97.12 (200 registros de 0x2A8).
// Deja el archivo al principio.
bool QuestScript_IsFormat098(FILE* fp)
{
    if (fseek(fp, 0, SEEK_END) != 0) return false;
    const long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    return size == 200L * QUEST_RECORD_098;
}

// Lee el quest.bmd de la 0.97.12 al layout del 0.97k (ver arriba) y cierra el
// archivo.  El gestor ya viene en cero.
uint CSQuest_OpenQuestScript098(BYTE* handle, FILE* fp)
{
    unsigned char in[QUEST_RECORD_098];
    for (int q = 0; q < 200; ++q) {
        crt_fread(in, QUEST_RECORD_098, 1, (int *)fp);
        BuxConvert_1(reinterpret_cast<char *>(in), QUEST_RECORD_098);
        ConvertQuestRecord098(in, handle + 8 + q * QUEST_RECORD_097, g_QuestItemLevel[q]);
    }
    crt_fclose(fp);
    for (int i = 0; i < 200; ++i)
        TextEngine::NormalizeTextFileInPlace((char *)(handle + 8 + i * QUEST_RECORD_097 + 5), 32);
    return 1;
}

// ── CSQuest_OpenQuestScript @ 0x00401040 — Quest_LoadBMD(this, path) ────────────────────
// __thiscall: reads binary .bmd quest data into a quest manager object.
// Parameters:
//   this  = pointer to quest manager object
//   path  = file path (e.g. "Data/Local/Quest.bmd")
// Returns: 1 on success (high 24 bits from fclose result, low byte = 1),
//          0 on failure (file not found).
//
// Layout:
//   this+8 onward = 0x7210 DWORDs (zeroed first), then filled with quest data.
//   File contains 200 records × 0x248 bytes each.
//   Each record is XOR-decrypted by BuxConvert_1(buf, 0x248) before copy
//   (IDA: BuxConvert_1).
//   Copy: 0x92 DWORDs (0x248 bytes) per record into this+8 (sequential).
// IDA: CSQuest::OpenQuestScript (0x00401040)
uint __cdecl CSQuest_OpenQuestScript(BYTE* handle, const char *path)
{
    CHAR msg[256];
    FILE *fp = (FILE *)crt_fopen(path, DAT_005580ac);
    if (!fp) {
        crt_sprintf(msg, "%s - File not exist.");
        // Note: original doesn't show a MessageBox here, just crt_sprintf
        return 0;
    }
    // zero out quest array: this+8, 0x7210 DWORDs
    DWORD *arr = (DWORD *)(handle + 8);
    for (int i = 0x7210; i != 0; i--)
        *arr++ = 0;

    // DESVIACION (0.98): el quest.bmd de la 0.97.12 tiene otro tamaño de registro.
    memset(g_QuestItemLevel, 0xFF, sizeof(g_QuestItemLevel));
    g_QuestFormat098 = QuestScript_IsFormat098(fp);
    if (g_QuestFormat098) return CSQuest_OpenQuestScript098(handle, fp);

    char *buf = (char *)operator_new(0x248);
    int   cnt = 200;
    arr = (DWORD *)(handle + 8);
    do {
        crt_fread(buf, 0x248, 1, (int *)fp);
        BuxConvert_1(buf, 0x248);
        const char *src = buf;
        DWORD      *dst = arr;
        for (int j = 0x92; j != 0; j--) {
            *dst++ = *(DWORD *)src;
            src += 4;
        }
        arr += 0x92;
        cnt--;
    } while (cnt != 0);
    operator_delete(buf);
    crt_fclose(fp);
    // DESVIACION (Fase 4, texto Unicode): el nombre de cada quest (+5, 32 bytes;
    // lo dibuja RenderText(..., questBase + 13)) a UTF-8;
    // lo que ya es UTF-8 se deja y el resto se
    // toma como Windows-1252 (NormalizeTextFileInPlace).
    for (int i = 0; i < 200; ++i)
        TextEngine::NormalizeTextFileInPlace((char *)(handle + 8 + i * 0x248 + 5), 32);
    // Ghidra shows: return CONCAT31((int3)((uint)fclose_result >> 8), 1)
    // i.e. success = low byte 1, upper bytes from fclose. Simplified:
    return 1;
}
