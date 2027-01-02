#pragma once
#include "assets/text/ClientText.h"

// Qué pasó con una línea de chat.
enum class ChatLine {
    Sent,      // salió al server
    Handled,   // la atendió el cliente (comandos propios)
    Kept,      // no salió y ya se avisó por qué: el que escribe no la pierde
};

extern "C" ChatLine Chat_SendChatLine(const char* text);
ChatLine __cdecl SendChat(char* Text);   // IDA: SendChat (0x004C1B90)

// Un turno del freno; con `false` ya se mostró el aviso.
bool Chat_TakeTurn();
// Avisa por qué no salió la línea. Un Enter sostenido no repite el aviso.
ChatLine Chat_Keep(const char* why);
ChatLine Chat_Keep(ClientTextId why);
