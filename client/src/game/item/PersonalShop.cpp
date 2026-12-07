// Tienda personal (0.98): estado del cliente y paquetes 0x3F.  Ver
// PersonalShop.h y, del lado del server, GameServer/PersonalShop.cpp.

#include "stdafx.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "game/item/PersonalShop.h"
#include "game/item/ItemDefines.h"
#include "net/Network.h"
#include "net/Recv/NetRecv.h"

#include <cstring>

#if MU_VERSION >= MU_VERSION_098

extern "C" BYTE OffsetPShopItems[PersonalShop::Slots * sizeof(ITEM)] = {};
extern "C" BYTE OffsetPShopViewItems[PersonalShop::Slots * sizeof(ITEM)] = {};

namespace PersonalShop {
namespace {

struct SignEntry {
    int key = -1;
    char text[TitleSize + 1] = {};
};

constexpr int MaxSigns = 75;      // MAX_VIEWPORT del server

bool s_Open = false;
char s_Title[TitleSize + 1] = {};
DWORD s_Price[Slots] = {};
int s_PendingCell = -1;
DWORD s_PendingPrice = 0;

bool s_Viewing = false;
int s_ViewKey = -1;
char s_ViewName[NameSize + 1] = {};
char s_ViewTitle[TitleSize + 1] = {};
DWORD s_ViewPrice[Slots] = {};

SignEntry s_Signs[MaxSigns];
Callbacks s_Callbacks;

inline int Body(const BYTE* Msg) { return (Msg[0] == 0xC1 || Msg[0] == 0xC3) ? 3 : 4; }
inline int ReadKey(const BYTE* p) { return (p[0] << 8) | p[1]; }   // SET_NUMBERHB primero
inline DWORD ReadDword(const BYTE* p) { DWORD v = 0; memcpy(&v, p, 4); return v; }

void CopyText(char* dst, int capacity, const BYTE* src, int length)
{
    int n = 0;
    while (n < length && n < capacity - 1 && src[n]) ++n;
    memcpy(dst, src, n);
    dst[n] = 0;
}

void ClearGrid(BYTE* pool)
{
    ITEM* items = (ITEM*)pool;
    for (int i = 0; i < Slots; ++i) {
        memset(&items[i], 0, sizeof(ITEM));
        items[i].Type = -1;
    }
}

void SetSign(int key, const BYTE* text)
{
    SignEntry* free = nullptr;
    for (SignEntry& sign : s_Signs) {
        if (sign.key == key) { CopyText(sign.text, sizeof(sign.text), text, TitleSize); return; }
        if (!free && sign.key < 0) free = &sign;
    }
    if (!free) {
        // Lleno: se recicla el de un jugador que ya no está en el viewport.
        for (SignEntry& sign : s_Signs) {
            if (FindCharacterIndex(sign.key) < 0) { free = &sign; break; }
        }
    }
    if (!free) return;
    free->key = key;
    CopyText(free->text, sizeof(free->text), text, TitleSize);
}

void RemoveSign(int key)
{
    for (SignEntry& sign : s_Signs) {
        if (sign.key == key) { sign.key = -1; sign.text[0] = 0; }
    }
}

void StopViewing()
{
    if (!s_Viewing) return;
    s_Viewing = false;
    s_ViewKey = -1;
    s_ViewName[0] = 0;
    s_ViewTitle[0] = 0;
    memset(s_ViewPrice, 0, sizeof(s_ViewPrice));
    ClearGrid(OffsetPShopViewItems);
    if (s_Callbacks.onViewClosed) s_Callbacks.onViewClosed();
}

void SendPacket(BYTE sub, const BYTE* body, int length)
{
    BYTE pkt[64] = {};
    pkt[0] = 0xC1;
    pkt[1] = (BYTE)(4 + length);
    pkt[2] = 0x3F;
    pkt[3] = sub;
    if (length > 0) memcpy(pkt + 4, body, length);
    // Encrypt=1 en HackPacketCheck.txt: va como C3 con serial.
    gNetwork.Send(pkt, 4 + length);
}

void PutName(BYTE* dst, const char* name)
{
    memset(dst, 0, NameSize);
    if (name) {
        size_t n = strlen(name);
        if (n > (size_t)NameSize) n = NameSize;
        memcpy(dst, name, n);
    }
}

// 0x05 y 0x13: [result][index:2][name:40][title:36][count] + count x
// [slot][item:7][value:4].
void ReadItemList(const BYTE* Msg, int Size, bool refresh)
{
    const int at = Body(Msg) + 1;
    if (Size < at + 1 + 2 + NameSize + TitleSize + 1) return;
    const int result = Msg[at];
    const int key = ReadKey(Msg + at + 1);
    if (result != 1) {
        if (!refresh && s_Callbacks.onResult) s_Callbacks.onResult(0x05, result);
        if (s_Viewing && s_ViewKey == key) StopViewing();
        return;
    }

    s_Viewing = true;
    s_ViewKey = key;
    CopyText(s_ViewName, sizeof(s_ViewName), Msg + at + 3, NameSize);
    CopyText(s_ViewTitle, sizeof(s_ViewTitle), Msg + at + 3 + NameSize, TitleSize);
    memset(s_ViewPrice, 0, sizeof(s_ViewPrice));
    ClearGrid(OffsetPShopViewItems);

    const int count = Msg[at + 3 + NameSize + TitleSize];
    const int stride = 1 + ITEM_INFO_SIZE + 4;
    int entry = at + 4 + NameSize + TitleSize;
    for (int i = 0; i < count; ++i, entry += stride) {
        if (entry + stride > Size) break;
        const int cell = Msg[entry] - SlotBase;
        if (cell < 0 || cell >= Slots) continue;
        InsertInventoryItem(OffsetPShopViewItems, GridW, GridH, cell, (BYTE*)Msg + entry + 1, true);
        s_ViewPrice[cell] = ReadDword(Msg + entry + 1 + ITEM_INFO_SIZE);
    }

    if (refresh) {
        if (s_Callbacks.onViewChanged) s_Callbacks.onViewChanged();
    } else if (s_Callbacks.onViewOpened) {
        s_Callbacks.onViewOpened();
    }
}

// Las grillas arrancan vacías (Type = -1): un ITEM en cero es un ítem válido.
struct GridInit {
    GridInit() { ClearGrid(OffsetPShopItems); ClearGrid(OffsetPShopViewItems); }
} s_GridInit;

} // namespace

void Reset()
{
    s_Open = false;
    s_Title[0] = 0;
    memset(s_Price, 0, sizeof(s_Price));
    s_PendingCell = -1;
    ClearGrid(OffsetPShopItems);
    s_Viewing = false;
    s_ViewKey = -1;
    s_ViewName[0] = 0;
    s_ViewTitle[0] = 0;
    memset(s_ViewPrice, 0, sizeof(s_ViewPrice));
    ClearGrid(OffsetPShopViewItems);
    for (SignEntry& sign : s_Signs) { sign.key = -1; sign.text[0] = 0; }
}

void ClearOwnGrid()
{
    ClearGrid(OffsetPShopItems);
    memset(s_Price, 0, sizeof(s_Price));
}

bool IsOpen() { return s_Open; }
const char* Title() { return s_Title; }
DWORD Price(int cell) { return (cell >= 0 && cell < Slots) ? s_Price[cell] : 0; }

void MoveOwnPrice(int fromCell, int toCell)
{
    if (fromCell < 0 || fromCell >= Slots || toCell < 0 || toCell >= Slots) return;
    const DWORD price = s_Price[fromCell];
    s_Price[fromCell] = 0;
    s_Price[toCell] = price;
}

void ForgetOwnPrice(int cell)
{
    if (cell >= 0 && cell < Slots) s_Price[cell] = 0;
}

bool AllPriced()
{
    const ITEM* items = (const ITEM*)OffsetPShopItems;
    int count = 0;
    for (int i = 0; i < Slots; ++i) {
        if (items[i].Type == -1 || items[i].Key == 0) continue;   // sólo la celda primaria
        if (s_Price[i] == 0) return false;
        ++count;
    }
    return count > 0;
}

void SendSetPrice(int cell, DWORD price)
{
    if (cell < 0 || cell >= Slots || price == 0 || price > MaxPrice) return;
    s_PendingCell = cell;
    s_PendingPrice = price;
    BYTE body[5];
    body[0] = (BYTE)(SlotBase + cell);
    memcpy(body + 1, &price, 4);   // el server lo arma como little endian
    SendPacket(0x01, body, sizeof(body));
}

void SendOpen(const char* title)
{
    BYTE body[TitleSize] = {};
    if (title) {
        size_t n = strlen(title);
        if (n > (size_t)TitleSize - 1) n = TitleSize - 1;
        memcpy(body, title, n);
    }
    CopyText(s_Title, sizeof(s_Title), body, TitleSize);
    SendPacket(0x02, body, sizeof(body));
}

void SendClose() { SendPacket(0x03, nullptr, 0); }

bool IsViewing() { return s_Viewing; }
int ViewKey() { return s_ViewKey; }
const char* ViewName() { return s_ViewName; }
const char* ViewTitle() { return s_ViewTitle; }
DWORD ViewPrice(int cell) { return (cell >= 0 && cell < Slots) ? s_ViewPrice[cell] : 0; }

void SendView(int key, const char* name)
{
    BYTE body[2 + NameSize];
    body[0] = (BYTE)(key >> 8);
    body[1] = (BYTE)key;
    PutName(body + 2, name);
    SendPacket(0x05, body, sizeof(body));
}

void SendBuy(int cell)
{
    if (!s_Viewing || cell < 0 || cell >= Slots) return;
    BYTE body[2 + NameSize + 1];
    body[0] = (BYTE)(s_ViewKey >> 8);
    body[1] = (BYTE)s_ViewKey;
    PutName(body + 2, s_ViewName);
    body[2 + NameSize] = (BYTE)(SlotBase + cell);
    SendPacket(0x06, body, sizeof(body));
}

void SendLeave()
{
    if (!s_Viewing) return;
    BYTE body[2 + NameSize];
    body[0] = (BYTE)(s_ViewKey >> 8);
    body[1] = (BYTE)s_ViewKey;
    PutName(body + 2, s_ViewName);
    SendPacket(0x07, body, sizeof(body));
    s_Viewing = false;
    s_ViewKey = -1;
    ClearGrid(OffsetPShopViewItems);
}

const char* Sign(int key)
{
    for (const SignEntry& sign : s_Signs) {
        if (sign.key == key) return sign.text;
    }
    return nullptr;
}

void SetCallbacks(const Callbacks& callbacks) { s_Callbacks = callbacks; }

} // namespace PersonalShop

using namespace PersonalShop;

// 0x3F — tienda personal.  `sub` es el byte que sigue al opcode.
void NetRecv_3F(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    (void)hdr; (void)bEncrypted;
    const int at = Body(Msg) + 1;   // después del subcódigo
    NetLog("NET:  -> 0x3F PersonalShop sub=%02X size=%d", sub, Size);

    switch (sub) {
    case 0x00: {   // carteles: [count] + count x [index:2][title:36]
        if (Size < at + 1) return;
        const int count = Msg[at];
        int entry = at + 1;
        for (int i = 0; i < count; ++i, entry += 2 + TitleSize) {
            if (entry + 2 + TitleSize > Size) break;
            SetSign(ReadKey(Msg + entry), Msg + entry + 2);
        }
        break;
    }
    case 0x01: {   // precio: [result][slot]
        if (Size < at + 2) return;
        const int result = Msg[at];
        const int cell = Msg[at + 1] - SlotBase;
        if (result == 1 && cell == s_PendingCell && cell >= 0 && cell < Slots) {
            s_Price[cell] = s_PendingPrice;
        }
        s_PendingCell = -1;
        if (s_Callbacks.onResult) s_Callbacks.onResult(0x01, result);
        break;
    }
    case 0x02: {   // apertura: [result]
        if (Size < at + 1) return;
        const int result = Msg[at];
        if (result == 1) {
            s_Open = true;
            // El cartel propio, como el 0.98.10 (registra el título al abrir).
            SetSign((int)HeroKey, (const BYTE*)s_Title);
            if (s_Callbacks.onOwnOpened) s_Callbacks.onOwnOpened();
        }
        if (s_Callbacks.onResult) s_Callbacks.onResult(0x02, result);
        break;
    }
    case 0x03: {   // cierre: [result][index:2]
        if (Size < at + 3) return;
        const int key = ReadKey(Msg + at + 1);
        if (key == (int)HeroKey) {
            s_Open = false;
            RemoveSign(key);
            if (s_Callbacks.onOwnClosed) s_Callbacks.onOwnClosed();
        } else {
            RemoveSign(key);
            if (s_Viewing && s_ViewKey == key) StopViewing();
        }
        break;
    }
    case 0x05:
        ReadItemList(Msg, Size, false);
        break;
    case 0x13:
        ReadItemList(Msg, Size, true);
        break;
    case 0x06: {   // compra: [result][index:2][item:7][slot]
        if (Size < at + 3 + ITEM_INFO_SIZE + 1) return;
        const int result = Msg[at];
        if (result == 1) {
            const int slot = Msg[at + 3 + ITEM_INFO_SIZE];
            InsertInventoryItem(OffsetInventoryItems, 8, 8, slot, (BYTE*)Msg + at + 3, false);
            SeedQuickPotionTypesFromInventory();
        }
        if (s_Callbacks.onResult) s_Callbacks.onResult(0x06, result);
        break;
    }
    case 0x08: {   // vendido: [slot][buyer:40].  El 0x28 borra la celda.
        if (Size < at + 1 + NameSize) return;
        const int cell = Msg[at] - SlotBase;
        ForgetOwnPrice(cell);
        char buyer[NameSize + 1];
        CopyText(buyer, sizeof(buyer), Msg + at + 1, NameSize);
        if (s_Callbacks.onSold) s_Callbacks.onSold(cell, buyer);
        break;
    }
    case 0x10: {   // título nuevo: [index:2][title:36][name:40]
        if (Size < at + 2 + TitleSize) return;
        const int key = ReadKey(Msg + at);
        SetSign(key, Msg + at + 2);
        if (s_Viewing && s_ViewKey == key) {
            CopyText(s_ViewTitle, sizeof(s_ViewTitle), Msg + at + 2, TitleSize);
            if (s_Callbacks.onViewChanged) s_Callbacks.onViewChanged();
        }
        break;
    }
    case 0x12: {   // la tienda que mirabas se cerró: [index:2]
        if (Size < at + 2) return;
        const int key = ReadKey(Msg + at);
        RemoveSign(key);
        if (s_Viewing && s_ViewKey == key) {
            StopViewing();
            if (s_Callbacks.onResult) s_Callbacks.onResult(0x12, 0);
        }
        break;
    }
    }
}

#endif
