#include "stdafx.h"
#include "net/Recv/NetRecv.h"
#include "ui/FriendWindow.h"

#include <cstring>

#if MU_VERSION >= MU_VERSION_098
// 0.98: amigos y correo (GameServer/Friend.h).  Los C2 traen la cabecera de
// tamaño de dos bytes, así que el cuerpo arranca un byte más adelante.
namespace {
constexpr int NameSize = 40;
inline int Body(const BYTE* Msg) { return (Msg[0] == 0xC1 || Msg[0] == 0xC3) ? 3 : 4; }
DWORD ReadDword(const BYTE* p) { DWORD v; memcpy(&v, p, 4); return v; }
WORD ReadWord(const BYTE* p) { WORD v; memcpy(&v, p, 2); return v; }
}

// 0xC0 — lista: [mailUnread:2][mailTotal:2][count:1] + count x [name:40][server:1].
void NetRecv_C0(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + 5) return;
    const int count = Msg[at + 4];
    FriendWindow::OnListBegin();
    for (int i = 0; i < count; ++i) {
        const int entry = at + 5 + i * (NameSize + 1);
        if (entry + NameSize + 1 > Size) break;
        FriendWindow::OnListEntry((const char*)Msg + entry, Msg[entry + NameSize]);
    }
}

// 0xC1 — resultado de un pedido: [result][name:40][server].
void NetRecv_C1(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + 2 + NameSize) return;
    FriendWindow::OnResult(Msg[at], (const char*)Msg + at + 1, Msg[at + 1 + NameSize]);
}

// 0xC2 — alguien pide ser amigo: [name:40].
void NetRecv_C2(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + NameSize) return;
    FriendWindow::OnIncoming((const char*)Msg + at);
}

// 0xC3 — borrado: [result][name:40].
void NetRecv_C3(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + 1 + NameSize) return;
    FriendWindow::OnDelete(Msg[at], (const char*)Msg + at + 1);
}

// 0xC4 — un amigo entró o salió: [name:40][server].
void NetRecv_C4(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + NameSize + 1) return;
    FriendWindow::OnState((const char*)Msg + at, Msg[at + NameSize]);
}

// 0xC5 — resultado de una carta: [result][window:4].
void NetRecv_C5(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + 5) return;
    FriendWindow::OnMailResult(Msg[at], ReadDword(Msg + at + 1));
}

// 0xC6 — una carta en la lista: [id:4][name:40][date:20][subject:64][state][gift].
void NetRecv_C6(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    const int state = at + 4 + NameSize + 20 + 64;
    if (Size < state + 2) return;
    FriendWindow::OnMailEntry(ReadDword(Msg + at), (const char*)Msg + at + 4,
                              (const char*)Msg + at + 4 + NameSize, (const char*)Msg + at + 4 + NameSize + 20,
                              Msg[state], Msg[state + 1] != 0);
}

// El regalo (FRIEND_MAIL_GIFT): [money:4][section][index:2][level][claimed].
FriendWindow::Gift ReadGift(const BYTE* p)
{
    FriendWindow::Gift gift;
    gift.money = ReadDword(p);
    gift.section = p[4];
    gift.index = ReadWord(p + 5);
    gift.level = p[7];
    gift.claimed = p[8] != 0;
    return gift;
}

// 0xC7 — texto de una carta: [id:4][photo:13][gift:9][size:2][body].  La foto
// es el CharSet del que la escribió, el ángulo y el zoom, y la pose
// (FRIEND_MAIL_PHOTO); el regalo lo pone la web del admin.
void NetRecv_C7(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    constexpr int PhotoSize = 13, GiftSize = 9;
    const int at = Body(Msg);
    const int text = at + 4 + PhotoSize + GiftSize + 2;
    if (Size < text) return;
    int size = ReadWord(Msg + at + 4 + PhotoSize + GiftSize);
    if (size > Size - text) size = Size - text;
    FriendWindow::OnMailText(ReadDword(Msg + at), Msg + at + 4, ReadGift(Msg + at + 4 + PhotoSize),
                             (const char*)Msg + text, size);
}

// 0xC9 — resultado de recibir un regalo: [result][id:4][gift:9].
void NetRecv_C9(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + 5 + 9) return;
    FriendWindow::OnGiftResult(Msg[at], ReadDword(Msg + at + 1), ReadGift(Msg + at + 5));
}

// 0xC8 — carta borrada: [result][id:4].
void NetRecv_C8(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)sub; (void)bEncrypted;
    const int at = Body(Msg);
    if (Size < at + 5) return;
    FriendWindow::OnMailDelete(Msg[at], ReadDword(Msg + at + 1));
}
#endif
