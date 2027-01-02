// Chat_Send.cpp

#include "stdafx.h"
#include "render/text/TextCore.h"
#include "game/entity/EntityName.h"
#include "net/NetText.h"
#include "globals.h"
#include "functions.h"
#include "net/Net.h"
#include "game/item/Skins.h"
#include "game/party/Party.h"
#include "platform/ITimer.h"
#include "ui/ChatRules.h"
#include "ui/ChatSend.h"

// SendChat @ 0x004C1B90
// Sends a chat message packet to server.
// Flow:
//   1-3. Pausa de 20 pasos y bloqueo del texto repetido: ver Chat_TakeTurn
//   4. Check if Hero->ID contains "webzen" substring (GM detection)
//   5. Build C1 packet with XOR encryption using 32-byte key
//   6. Net_Send the encrypted chat packet
bool __cdecl Chat_TryFortniteCommand(const char* text);

extern "C" bool GuildMark_HeroHasNone();   // net/Recv/Recv_Guild.cpp

ChatLine Chat_Keep(const char* why)
{
    static std::string s_last;
    static DWORD s_when = 0;
    const DWORD now = Platform::GetTimer().Ticks();
    if (s_last != why || now - s_when >= 1000) {
        s_last = why;
        s_when = now;
        UIChatLogWindow_AddText("", why, 1);
    }
    return ChatLine::Kept;
}

ChatLine Chat_Keep(ClientTextId why) { return Chat_Keep(gClientText.Get(why)); }

// DESVIACION: el binario descartaba en silencio la línea que llegaba antes de
// 20 pasos de la anterior (ChatTime > 0x32) o que la repetía antes de 70. Ahora
// se puede conversar de corrido, y lo que pasa el freno se avisa.
bool Chat_TakeTurn()
{
    static ChatRules::Brake s_brake;
    if (s_brake.Take(Platform::GetTimer().Ticks())) return true;
    Chat_Keep(ClientTextId::ChatTooFast);
    return false;
}

ChatLine __cdecl SendChat(char* Text) {
    // 0x004C1B90 — Sends chat message packet to server (454 lines decompiled).
    // ~60% of original is anti-tamper XOR key init + dead forward/reverse loops.
    // Real logic:
    //   1-3. Pausa y bloqueo del texto repetido: ver Chat_TakeTurn
    //   4. GM name check: if Hero->ID contains "webzen", skip chat (anti-impersonation)
    //   5. Dead check: if Hero->Dead, check if Text starts with GM command (DAT_07d3cdd4)
    //   6. Whisper block commands: "/whisper" → toggle m_bBlockWhisper_1
    //   7. Build C1 packet: [C1][len][01][heroID 10 bytes][text up to 60 bytes]
    //   8. XOR-encrypt payload with 32-byte key, fix header, send via socket

    // Comando temporal de pruebas de animaciones propias (no va al server).
    if (Chat_TryFortniteCommand(Text)) return ChatLine::Handled;

    // 0.97.51: /skin <código> canjea un código de skins (no va al chat).
    if (Skins::TryChatCommand(Text)) return ChatLine::Handled;

    // GM name check: if Hero->ID contains "webzen" substring, block
    // Hero is char* (DAT_07abf5d8), ID at offset 0x1C1
    {
        const char* heroId = EntityName::Get(Hero);
        const char* webzenStr = &DAT_005592dc;  // "webzen" string in binary
        int webzenLen = (int)strlen(webzenStr);
        if (webzenLen > 0) {
            int heroIdLen = (int)strlen(heroId);
            int diff = heroIdLen - webzenLen;
            if (diff >= 0) {
                for (int i = 0; i <= diff; i++) {
                    if (strncmp(heroId + i, webzenStr, webzenLen) == 0) {
                        // Found "webzen" in hero name — block chat (anti-impersonation)
                        return ChatLine::Kept;
                    }
                }
            }
        }
    }

    // If hero is dead, check for GM command prefix
    // Dead at offset 0x2FD in CHARACTER struct
    if (*(BYTE*)&((CHARACTER*)(uintptr_t)(Hero))->Dead != '\0') {
        // Only allow GM command (DAT_07d3cdd4) when dead
        int cmdLen = (int)strlen(&DAT_07d3cdd4);
        if (cmdLen > 0 && strncmp(Text, &DAT_07d3cdd4, cmdLen) == 0) {
            return Chat_Keep(ClientTextId::ChatWhileDead);  // block GM commands from dead players
        }
    }
    else {
        // Alive: check whisper block toggle commands
        if (Text[0] == '/') {
            // Check "/whisperblock on" command (DAT_07d3d284)
            int len1 = (int)strlen(&DAT_07d3d284);
            if (len1 > 0 && strncmp(Text, &DAT_07d3d284, len1) == 0) {
                // `m_bBlockWhisper_1` es el GLOBAL 0x07E11DAC,
                // que ya leen Net_Process (F3 toggle) y Chat_InputTick.
                m_bBlockWhisper_1 = 1;
                UIChatLogWindow_AddText((const char*)&strID, &DAT_07d3d608, 1);
                return ChatLine::Handled;
            }
            // Check "/whisperblock off" command (DAT_07d3d3b0)
            int len2 = (int)strlen(&DAT_07d3d3b0);
            if (len2 > 0 && strncmp(Text, &DAT_07d3d3b0, len2) == 0) {
                m_bBlockWhisper_1 = 0;   // mismo global que el "on" (IDA L129/L135)
                UIChatLogWindow_AddText((const char*)&strID, &DAT_07d3d734, 1);
                return ChatLine::Handled;
            }
        }
    }

    // El server descarta sin avisar el chat de party y de guild del que no tiene. Si
    // no es seguro que falta el guild, la línea sale y decide el server.
    if (Text[0] == '~' && PartyNumber <= 0) return Chat_Keep(ClientTextId::ChatNoParty);
    if (Text[0] == '@' && GuildMark_HeroHasNone()) return Chat_Keep(ClientTextId::ChatNoGuild);
    if (!Chat_TakeTurn()) return ChatLine::Kept;

    // Build chat packet
    BYTE pkt[0x400];
    memset(pkt, 0, sizeof(pkt));
    int pos = 0;

    pkt[pos++] = 0xC1;  // packet type
    pkt[pos++] = 0;     // length placeholder
    // 004C1B90 inicializa el byte de cabecera del chat con 0 (buf[4]); el
    // GameServer despacha PMSG_CHAT_RECV por head 0x00.  0x01 pertenece al
    // byte auxiliar de la pila de IDA, no al paquete transmitido.
    pkt[pos++] = 0x00;  // opcode: chat (IDA: C1 <len> 00)

    // name[40] con el nombre del héroe (0.97.40).
    NetText::ToServer(pkt + pos, NetText::CharacterNameSize, EntityName::Get(Hero));
    pos += (int)NetText::CharacterNameSize;

    // Mensaje con su NUL, hasta 200 bytes sin partir un cluster.
    const int textLen = (int)TextEngine::FitBytes(Text, NetText::ChatMessageSize - 1);
    memcpy(pkt + pos, Text, textLen);
    pkt[pos + textLen] = 0;
    pos += textLen + 1;

    short totalLen = (short)pos;

    pkt[1] = (BYTE)totalLen;

    // IDA 004C1B90 cifra cada byte contra el ANTERIOR ya transmitido (chain-XOR
    // ascendente desde el byte 3); es el mismo que aplica CNetwork en los C1.
    gNetwork.SendC1(pkt, totalLen);
    return ChatLine::Sent;
}
