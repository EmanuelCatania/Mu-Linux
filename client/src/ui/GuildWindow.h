#pragma once

// 0.99: ventana de guild de tres pestañas (Guild / Miembros / Alianza), con
// los cargos, la alianza y el guild hostil, y los cuadros de pedido que llegan
// de otro maestro.  Reemplaza al panel de miembros del 0.97k; la creación de
// guild (editor de marca) sigue siendo la de siempre.
//
// También guarda lo que el server manda de cada jugador a la vista (cargo y
// relación con el héroe) y el nombre de la alianza de cada guild: la entidad
// no tiene campos para eso.

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

struct CHARACTER;

namespace GuildWindow {

enum Status { StatusMember = 0, StatusBattleMaster = 32, StatusSubMaster = 64, StatusMaster = 128, StatusNone = 255 };
enum Relation { RelationNone = 0, RelationUnion = 1, RelationRival = 2, RelationUnionHead = 4 };

// Datos del viewport de guild (C2:5A y C2:5B).
void SetUnionName(int markRow, const unsigned char* serverName);
const char* UnionName(int markRow);
void SetUnionGuilds(const unsigned char* unionName, const unsigned char* names, int count);   // C2:68
void SetEntity(int slot, unsigned char status, unsigned char relation);
void ClearEntity(int slot);
int EntityStatus(const CHARACTER* c);
int EntityRelation(const CHARACTER* c);
bool IsRival(const CHARACTER* c);

// Líneas de la etiqueta que van arriba del nombre, como en la 5.2:
//   <guild><guild>...      (los de su alianza, la cabeza primera)
//   [guild] Sub-maestro    (el cargo, si tiene)
// La alianza ocupa hasta tres renglones; si no entran todos, termina en "+N".
// Devuelve cuántas hay; 0 si no es un jugador con guild.
constexpr int kUnionLines = 3, kLabelLines = kUnionLines + 1, kLabelLine = 112;
int LabelLines(const CHARACTER* c, char (&out)[kLabelLines][kLabelLine]);

// Paquetes.
void OnGuildList(const unsigned char* Msg, int Size);       // C2:52
void OnAssignStatus(const unsigned char* Msg, int Size);    // C1:E1
void OnRelationRequest(const unsigned char* Msg, int Size); // C1:E5
void OnRelationResult(const unsigned char* Msg, int Size);  // C1:E6
void OnUnionList(const unsigned char* Msg, int Size);       // C2:E9
void OnUnionKick(const unsigned char* Msg, int Size);       // C1:EB

// Pedido a otro maestro (comandos de chat y ventana de comandos).
void RequestRelation(int relation, int request, const CHARACTER* target);

// Panel (en el lugar del de miembros) y cuadro modal (encima de todo).
void Render(int x, int y);
void UpdatePanel(int x, int y);
void RenderModal();
void UpdateModal();
bool ModalContains(int x, int y);
bool Wheel(int notches);
void Reset();

}

#endif
