#pragma once
// Chaos Castle (0.98).  El 0.97.11 no tiene el evento: la lógica sale del
// cliente de MU 5.2 (CSChaosCastle.cpp, NewChaosCastleSystem.cpp y los ganchos
// de ZzzCharacter.cpp, ZzzObject.cpp y WSclient.cpp) y el contrato de paquetes
// es el del server de Mu-Linux (doc-port/chaos-castle-0.98-plan.md):
//
//   C->S C1:91      {4, ItemLevel}                    consulta del horario
//   S->C C1:91      {4, RemainTimeH, Entered, RemainTimeL}   minutos = MAKEWORD(L, H)
//   C->S C1:AF:01   {level, slot}                     entrar (slot = 12 + celda)
//   S->C C1:AF:01   {result}                          0 ok, 1 requisitos, 2 cerrado,
//                                                     5 lleno, 7 zen, 8 PK
//   C->S C1:AF:02   {x, y}                            quieto 10 s sobre un tile sin piso
//   S->C C1:9B      estados 5..10                     arranque, tick, fin y anillos
//   S->C C1:92      tipos 10..13                      cuentas regresivas
//   S->C C1:93      flag 0xFE                         resultado
//
// Los seis niveles son los mapas 18..23 (MAP_CHAOS_CASTLE1..6).


#if MU_VERSION >= MU_VERSION_098

using BYTE = unsigned char;
struct OBJECT;
struct CHARACTER;

// Item que da la entrada: Armor of Guardsman (13,29).
constexpr int CHAOS_CASTLE_ENTRY_ITEM = 13 * 32 + 29;
// Tipos de las cuentas regresivas del 0x92 (el cliente le suma 1 al byte).
constexpr int CHAOS_CASTLE_COUNTDOWN_FIRST = 11;
constexpr int CHAOS_CASTLE_COUNTDOWN_LAST = 14;

// ── Red ─────────────────────────────────────────────────────────────────────
// Click derecho sobre el Armor of Guardsman: guarda el item y pide el horario.
void ChaosCastle_RequestOpenTime(int itemLevel, int inventorySlot);
// 0x91 tipo 4: cartel con el horario y los botones para entrar.
void ChaosCastle_OnOpenTime(const BYTE* msg, int size);
// Botón OK del cartel: C1:AF:01 con el item guardado.
void ChaosCastle_ConfirmEnter();
// C1:AF (subcódigo en msg[3]).
void ChaosCastle_OnPacketAF(const BYTE* msg, int size);
// 0x9B, estados 5..10.
void ChaosCastle_OnMatchState(BYTE state, int remainTime, int maxMonster, int curMonster);
// 0x93 con flag 0xFE: un registro (name[40], MonsterKill, RewardExp, UserKill).
void ChaosCastle_OnResult(BYTE success, const BYTE* record, int size);

// ── Interfaz ───────────────────────────────────────────────────────────────
// Formato de la cuenta regresiva del tipo (11..14), o nullptr si no es de CC.
const char* ChaosCastle_CountDownText(int type);
// Las dos líneas del cartel de entrada (MESSAGE_CHAOS_CASTLE_ENTER).
const char* ChaosCastle_DialogLine(int line);
// El cartel de resultado (MESSAGE_BLOOD_CASTLE_RESULT) es de CC y no de BC.
bool ChaosCastle_ResultPending();
void ChaosCastle_ClearResult();
int ChaosCastle_RenderResult();
// Cartel lateral con el tiempo y los que quedan (Render_MapLoadText_).
void ChaosCastle_RenderSidePanel();

// ── Mundo ──────────────────────────────────────────────────────────────────
// MoveObjects: antes del recorrido, por objeto y después del recorrido.
void ChaosCastle_MoveObjectsBegin();
void ChaosCastle_MoveObject(OBJECT* o, bool visible);
void ChaosCastle_MoveObjectsEnd();
// CreateObject: los muros que caen y los de reemplazo arrancan ocultos.
void ChaosCastle_CreateObject(OBJECT& o, int type);
// Después de WorldEffects_Tick, con los huesos del objeto en g_BoneScratch.
void ChaosCastle_ObjectVisual(OBJECT* o);
// Tick de los personajes, después de MoveCharactersClient.
void ChaosCastle_TickCharacters();
// ReceiveDie: caída al vacío sobre un tile sin piso.
void ChaosCastle_OnDie(CHARACTER* c);
// El personaje se dibuja con Angel.bmd (5.2 MODEL_ANGEL).
bool ChaosCastle_DrawsAsAngel(const CHARACTER* c);
constexpr int MODEL_CHAOS_CASTLE_ANGEL = 965;

// ── Monstruos 162..173 ─────────────────────────────────────────────────────
bool ChaosCastle_IsMonster(int type);
CHARACTER* ChaosCastle_CreateMonster(int type, int key, int x, int y);
// 5.2 AttackEffect: los soldados de ataque a distancia (163..173 impares) no
// tiran la Energy Ball de los monstruos.  1 = ballesta, 2 = báculo, 0 = ninguno.
int ChaosCastle_RangedKind(const CHARACTER* c);

#endif
