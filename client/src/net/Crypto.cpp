#include <cstdint>
// Crypto.cpp
// Packet encryption / decryption routines and hash table operations.
//
// Packet_DecryptByte @ 0x00404330 — Packet_DecryptByte
// Packet_EncryptByte @ 0x00423710 — Packet_EncryptByte
// Packet_EncryptDword @ 0x00423760 — Packet_EncryptDword
// Buffer_XorKey3 @ 0x00423c40 — Buffer_XorKey3
// Packet_EncryptBuffer @ 0x00404400 — Packet_EncryptBuffer (0x584 bytes)
// Packet_DecryptDword @ 0x00409e20 — Packet_DecryptDword
// HashTable_Insert @ 0x00403f80 — HashTable_Insert
// HashTable_GetNode @ 0x00404280 — HashTable_GetValue
// IDA: CWsctlc::GetSocket (0x0043DCC0)
//
// Key global:
//   DAT_00559050 — 16-byte XOR key table (indices 0..15)

#include "stdafx.h"
#include "game/physics/ClothTypes.h"
#include "render/BufferedDraw.h"
#include "game/entity/ClothPresentation.h"
#include "platform/IFileSystem.h"
#include "platform/Text.h"
#include "platform/ISocket.h"
#include "net/Ping.h"

void __fastcall Quest_AnswerHitTest(void*);
void  __fastcall SpringNode_Ctor(void *node);
int   __cdecl    Cloth_SpringRange(uintptr_t a1, uintptr_t a3, const float *range);
void  __cdecl    Cloth_SpringEqual(uintptr_t a1, uintptr_t a3, float rest);
char  __fastcall VerletSystem_Flush(uintptr_t a1);
DWORD* __cdecl   ClothAnchor_Ctor(DWORD *node);
void  __fastcall Spring_StoreEdge(void *sys, int idx, short na, short nb, float rest_scaled, float dist, BYTE flags);
extern void __cdecl operator_delete(void* ptr);
// -- Declaraciones de funciones que viven en otros modulos --------------
void __fastcall CSQuest_clearQuest(void* param_1);
void __fastcall SpringNode_SetPos(void *node, float x, float y, float z, int pinned);
void __fastcall SpringNode_GetPos(void *node, float *out);
float __fastcall SpringNode_Delta(void *a, uintptr_t b, float *c);
void __fastcall ClothAnchor_SetParams(void *node, float p1, float p2, float p3, float radius, int boneIdx);
void __fastcall FUN_0053cbf0(int *param_1);
static void __cdecl FUN_0053cc00_impl(void* param_1);

// Packet_DecryptByte — Packet_DecryptByte
// Decrypts a single byte: *param_2 → *param_1
// Decrypt steps: b -= 0x23; b ^= key[b]; b += 0xb9
// IDA: Packet_DecryptByte (0x00404330)
void __cdecl Packet_DecryptByte(void *param_1_v,void *param_2_v)
{
  byte *param_1 = (byte*)param_1_v;
  byte *param_2 = (byte*)param_2_v;
  byte *pbVar1;
  byte bVar2;

  pbVar1 = (byte*)operator_new(1);
  bVar2 = *param_2;
  *pbVar1 = bVar2;
  bVar2 = bVar2 - 0x23;
  *pbVar1 = bVar2;
  bVar2 = (bVar2 ^ PacketXorKey16[0]) + 0xb9;
  *pbVar1 = bVar2;
  *param_1 = bVar2;
  operator_delete(pbVar1);
  return;
}

// Packet_EncryptByte — Packet_EncryptByte
// Encrypts a single byte (param_2) into param_1.
// Encrypt steps: b += 0x47; b ^= key[b]; randomize *param_2
// IDA: Packet_EncryptByte (0x00423710)
void __cdecl Packet_EncryptByte(void *param_1_v,void *param_2_v)
{
  byte *param_1 = (byte*)param_1_v;
  char *param_2 = (char*)param_2_v;
  char cVar1;
  byte *pbVar2;
  int iVar3;

  pbVar2 = (byte*)operator_new(1);
  cVar1 = *param_2;
  *pbVar2 = cVar1 + 0x47U;
  *pbVar2 = (cVar1 + 0x47U ^ PacketXorKey16[0]) + 0x23;
  iVar3 = _rand();
  *param_2 = (char)iVar3;
  *param_1 = *pbVar2;
  operator_delete(pbVar2);
  return;
}

// Packet_EncryptDword — Packet_EncryptDword
// Encrypts a 4-byte block (param_2) into param_1.
// Cada byte: b += 0x47; b ^= key[i%16]; chain-XOR con el byte siguiente;
// randomize source bytes with _rand().
// IDA: Packet_EncryptDword (0x00423760)
void __cdecl Packet_EncryptDword(void *param_1_v,void *param_2_v)
{
  undefined4 *param_1 = (undefined4*)param_1_v;
  undefined4 *param_2 = (undefined4*)param_2_v;
  byte bVar1;
  byte *pbVar2;
  int iVar3;
  uint uVar4;
  byte *pbVar5;
  uint uVar6;

  pbVar2 = (byte*)operator_new(4);
  uVar6 = 0;
  *(undefined4 *)pbVar2 = *param_2;
  pbVar5 = pbVar2;
  do {
    bVar1 = *pbVar5;
    uVar4 = uVar6 & 0x8000000f;
    *pbVar5 = bVar1 + 0x47;
    if ((int)uVar4 < 0) {
      uVar4 = (uVar4 - 1 | 0xfffffff0) + 1;
    }
    bVar1 = (PacketXorKey16[uVar4] ^ bVar1 + 0x47) + 0x23;
    *pbVar5 = bVar1;
    if (uVar6 < 3) {
      *pbVar5 = pbVar2[uVar6 + 1] ^ bVar1;
    }
    iVar3 = _rand();
    reinterpret_cast<byte*>(param_2)[uVar6] = (byte)iVar3;
    uVar6 = uVar6 + 1;
    pbVar5 = pbVar5 + 1;
  } while (uVar6 < 4);
  *param_1 = *(undefined4 *)pbVar2;
  operator_delete(pbVar2);
  return;
}

// Packet_EncryptBuffer — Packet_EncryptBuffer
// Encrypts a 0x584-byte (1412-byte) buffer param_2 into param_1.
// Allocates temp heap buffer, applies chain-XOR with key table (16 bytes),
// then randomizes source bytes.
// IDA: Packet_EncryptBuffer (0x00404400)
void __cdecl Packet_EncryptBuffer(void *param_1_v,void *param_2_v)
{
  undefined4 *param_1 = (undefined4*)param_1_v;
  undefined4 *param_2 = (undefined4*)param_2_v;
  byte bVar1;
  byte *pbVar2;
  uint uVar3;
  int iVar4;
  undefined4 *puVar5;
  byte *pbVar6;
  uint uVar7;

  pbVar2 = (byte*)operator_new(0x584);
  puVar5 = param_2;
  pbVar6 = pbVar2;
  for (iVar4 = 0x161; iVar4 != 0; iVar4 = iVar4 + -1) {
    *(undefined4 *)pbVar6 = *puVar5;
    puVar5 = puVar5 + 1;
    pbVar6 = pbVar6 + 4;
  }
  uVar7 = 0;
  pbVar6 = pbVar2;
  do {
    bVar1 = *pbVar6;
    *pbVar6 = bVar1 + 0x47;
    uVar3 = uVar7 & 0x8000000f;
    if ((int)uVar3 < 0) {
      uVar3 = (uVar3 - 1 | 0xfffffff0) + 1;
    }
    bVar1 = (PacketXorKey16[uVar3] ^ bVar1 + 0x47) + 0x23;
    *pbVar6 = bVar1;
    if (uVar7 < 0x583) {
      *pbVar6 = pbVar2[uVar7 + 1] ^ bVar1;
    }
    iVar4 = _rand();
    reinterpret_cast<byte*>(param_2)[uVar7] = (byte)iVar4;
    uVar7 = uVar7 + 1;
    pbVar6 = pbVar6 + 1;
  } while (uVar7 < 0x584);
  pbVar6 = pbVar2;
  for (iVar4 = 0x161; iVar4 != 0; iVar4 = iVar4 + -1) {
    *param_1 = *(undefined4 *)pbVar6;
    pbVar6 = pbVar6 + 4;
    param_1 = param_1 + 1;
  }
  operator_delete(pbVar2);
  return;
}

// Packet_DecryptDword — Packet_DecryptDword
// Decrypts a 4-byte block param_2 into param_1.
// Reverse chain-XOR then: b = (key[i%16] ^ (b-0x23)) + 0xb9
// IDA: FUN_00409E20 (0x00409E20)
void __cdecl Packet_DecryptDword(void *param_1_v,void *param_2_v)
{
  undefined4 *param_1 = (undefined4*)param_1_v;
  undefined4 *param_2 = (undefined4*)param_2_v;
  byte bVar1;
  undefined4 *puVar2;
  uint uVar3;
  uint uVar4;
  int iVar5;

  puVar2 = (undefined4*)operator_new(4);
  iVar5 = 4;
  *puVar2 = *param_2;
  uVar3 = 3;
  do {
    if (uVar3 < 3) {
      reinterpret_cast<byte*>(puVar2)[uVar3] =
           reinterpret_cast<byte*>(puVar2)[uVar3] ^ reinterpret_cast<byte*>(puVar2)[uVar3 + 1];
    }
    bVar1 = reinterpret_cast<char*>(puVar2)[uVar3] - 0x23;
    uVar4 = uVar3 & 0x8000000f;
    reinterpret_cast<byte*>(puVar2)[uVar3] = bVar1;
    if ((int)uVar4 < 0) {
      uVar4 = (uVar4 - 1 | 0xfffffff0) + 1;
    }
    reinterpret_cast<byte*>(puVar2)[uVar3] = (PacketXorKey16[uVar4] ^ bVar1) + 0xb9;
    uVar3 = uVar3 - 1;
    iVar5 = iVar5 + -1;
  } while (iVar5 != 0);
  *param_1 = *puVar2;
  operator_delete((undefined *)puVar2);
  return;
}

// IDA: HashTable_Insert (0x00403F80)
// Inserta (clave=param_1, valor=return_addr) en la hash table (this).
// Busca un slot vacío o coincidente por sondeo lineal (stride 1 mod capacidad).
// Llama a CErrorReport_Write con un mensaje de error si la tabla está llena.
void __cdecl HashTable_Insert(void *this_,void *param_1_v,void *param_2_v)
{
  undefined4 param_1 = *(undefined4*)param_1_v;
  undefined4 param_2 = *(undefined4*)param_2_v;
  uint uVar1;
  int iVar2;
  int iVar3;
  byte *pbVar4;
  byte *pbVar5;
  byte *pbVar6;
  bool bVar7;
  bool bVar8;
  undefined4 unaff_retaddr = 0;
  uint uVar9;
  byte abStack_8 [8];

  // Ofuscación por HashTable: si la tabla no fue construida (vtable==NULL
  // o capacity==0) no hace nada (anti-tamper, no es lógica de juego).
  // La tabla anti-tamper queda inerte: el slot 0 debe conservar la clave 0.
  return;
  // Contexto con campos de tamaño puntero, igual que g_HashTableCtx:
  // [0] vtable, [1] array de valores (uintptr_t), [2] array de claves (DWORD), [3] capacidad.
  uintptr_t *ctx = (uintptr_t *)this_;
  if (this_ == nullptr || ctx[0] == 0 || ctx[3] == 0) return;
  uVar1 = (**(code **)(*(intptr_t *)this_ + 3 * sizeof(void*)))(&param_2);
  abStack_8[0] = 0;
  abStack_8[1] = 0;
  abStack_8[2] = 0;
  abStack_8[3] = 0;
  uVar9 = 0;
  if (ctx[3] != 0) {
    do {
      iVar2 = 4;
      bVar7 = false;
      iVar3 = 0;
      bVar8 = true;
      pbVar6 = (byte *)((DWORD *)ctx[2] + uVar1);
      pbVar4 = (byte *)&param_1;
      pbVar5 = pbVar6;
      do {
        if (iVar2 == 0) break;
        iVar2 = iVar2 + -1;
        bVar7 = *pbVar4 < *pbVar5;
        bVar8 = *pbVar4 == *pbVar5;
        pbVar4 = pbVar4 + 1;
        pbVar5 = pbVar5 + 1;
      } while (bVar8);
      if (!bVar8) {
        iVar3 = (1 - (uint)bVar7) - (uint)(bVar7 != 0);
      }
      if (iVar3 == 0) {
        ((uintptr_t *)ctx[1])[uVar1] = (uintptr_t)unaff_retaddr;
        ((DWORD *)ctx[2])[uVar1] = param_1;
        return;
      }
      iVar2 = 4;
      bVar7 = false;
      iVar3 = 0;
      bVar8 = true;
      pbVar4 = abStack_8;
      do {
        if (iVar2 == 0) break;
        iVar2 = iVar2 + -1;
        bVar7 = *pbVar4 < *pbVar6;
        bVar8 = *pbVar4 == *pbVar6;
        pbVar4 = pbVar4 + 1;
        pbVar6 = pbVar6 + 1;
      } while (bVar8);
      if (!bVar8) {
        iVar3 = (1 - (uint)bVar7) - (uint)(bVar7 != 0);
      }
      if (iVar3 == 0) {
        ((uintptr_t *)ctx[1])[uVar1] = (uintptr_t)unaff_retaddr;
        ((DWORD *)ctx[2])[uVar1] = param_1;
        return;
      }
      uVar1 = (uVar1 + 1) % (uint)ctx[3];
      uVar9 = uVar9 + 1;
    } while (uVar9 < (uint)ctx[3]);
  }
  CErrorReport_Write(&DAT_055c9bf0,"Hash table full!!! Insert");
  return;
}

// IDA: HashTable_GetNode (0x00404280)
// Busca param_1 en la hash table (this), devuelve el valor asociado o 0.
// Devuelve 0 (no encontrado) sin error; a diferencia de Insert, que avisa si está llena.
void* __cdecl HashTable_GetNode(void *this_,void *param_1_v)
{
  undefined4 param_1 = *(undefined4*)param_1_v;
  uint uVar1;
  int iVar2;
  int iVar3;
  byte *pbVar4;
  byte *pbVar5;
  byte *pbVar6;
  bool bVar7;
  bool bVar8;
  uint uVar9;
  byte abStack_8 [4] = {0, 0, 0, 0};
  undefined4 local_4;

  local_4 = param_1;
  if (sizeof(void*) != 4) return (void*)0;
  // Contexto con campos de tamaño puntero, igual que g_HashTableCtx:
  // [0] vtable, [1] array de valores (uintptr_t), [2] array de claves (DWORD), [3] capacidad.
  uintptr_t *ctx = (uintptr_t *)this_;
  if (this_ == nullptr || ctx[0] == 0 || ctx[3] == 0) return (void*)0;
  uVar1 = (**(code **)(*(intptr_t *)this_ + 3 * sizeof(void*)))(&param_1);
  uVar9 = 0;
  undefined4 stack0xfffffff4 = local_4;
  if (ctx[3] != 0) {
    do {
      iVar2 = 4;
      bVar7 = false;
      iVar3 = 0;
      bVar8 = true;
      pbVar6 = (byte *)((DWORD *)ctx[2] + uVar1);
      pbVar4 = (byte*)&stack0xfffffff4;
      pbVar5 = pbVar6;
      do {
        if (iVar2 == 0) break;
        iVar2 = iVar2 + -1;
        bVar7 = *pbVar4 < *pbVar5;
        bVar8 = *pbVar4 == *pbVar5;
        pbVar4 = pbVar4 + 1;
        pbVar5 = pbVar5 + 1;
      } while (bVar8);
      if (!bVar8) {
        iVar3 = (1 - (uint)bVar7) - (uint)(bVar7 != 0);
      }
      if (iVar3 == 0) {
        return (void*)0;
      }
      iVar2 = 4;
      bVar7 = false;
      iVar3 = 0;
      bVar8 = true;
      pbVar4 = abStack_8;
      do {
        if (iVar2 == 0) break;
        iVar2 = iVar2 + -1;
        bVar7 = *pbVar4 < *pbVar6;
        bVar8 = *pbVar4 == *pbVar6;
        pbVar4 = pbVar4 + 1;
        pbVar6 = pbVar6 + 1;
      } while (bVar8);
      if (!bVar8) {
        iVar3 = (1 - (uint)bVar7) - (uint)(bVar7 != 0);
      }
      if (iVar3 == 0) {
        if (uVar1 == 0xffffffff) {
          return (void*)0;
        }
        return (void*)((uintptr_t *)ctx[1])[uVar1];
      }
      uVar1 = (uVar1 + 1) % (uint)ctx[3];
      uVar9 = uVar9 + 1;
    } while (uVar9 < (uint)ctx[3]);
  }
  CErrorReport_Write(&DAT_055c9bf0,"Hash table full!!! GetIndex");
  return (void*)0;
}

// IDA: CWsctlc::GetSocket (0x0043DCC0)
int __fastcall CWsctlc_GetSocket(uintptr_t param_1)
{
  return *(int *)(param_1 + 8);
}

// CSimpleModulus (Encode/Decode y sus bloques) se quitó en el protocolo 15:
// los C3/C4 viajan en claro dentro del canal cifrado.  El port de IDA queda en
// el historial de git (`git log -S CSimpleModulus_Encode`).

// Quest_FullInit @ 0x00403EA0 (73 bytes) — Quest class full init
void __fastcall Quest_FullInit(void *param_1_raw) {
    BYTE* param_1 = static_cast<BYTE*>(param_1_raw);
    // El slot de vtable conserva cuatro bytes hasta migrar el layout en B2.
    *reinterpret_cast<std::uint32_t*>(param_1) = static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(&PTR_LAB_005524b8));
    if (g_csQuest == 0) g_csQuest = reinterpret_cast<uintptr_t>(param_1);
    *(param_1 + 4) = 0xff;
    *(param_1 + 0x1c87a) = 0;
    *(param_1 + 0x1c87b) = 0;
    *(param_1 + 0x1c87d) = 0;
    *(param_1 + 0x1c87e) = 0;
    *(param_1 + 0x1c87f) = 0;
    *reinterpret_cast<short*>(param_1 + 0x1c880) = 0;
    // IDA cierra con `unk_567500 = off_5524B4`, el segundo tramo del swap de
    // vtable del ctor (0x5524B4 = {0x403F10 ~dtor, 0x403F50, ...}; el primer
    // store usa &0x5524B8, o sea la entrada siguiente).  Queda SIN portar a
    // proposito: en todo el binario no hay un solo despacho virtual sobre el
    // objeto de quest -- los nueve consumidores llaman directo
    // (CSQuest__setQuestLists, __ShowQuestNpcWindow, __clearQuest...), asi que
    // el puntero de +0 nunca se deferencia.  Si algun dia aparece una llamada
    // por vtable, esto hay que restaurarlo.
}

// Quest_SetVTable @ 0x00403EF0 (17 bytes) — quest vtable init
// IDA: sub_403EF0 (0x00403EF0); Ghidra: FUN_00403ef0
void __fastcall Quest_SetVTable(void* param_1) {
    // El slot de vtable conserva cuatro bytes hasta migrar el layout en B2.
    *reinterpret_cast<std::uint32_t*>(param_1) = static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(&PTR_LAB_005524b8));
    g_csQuest = 0;
}

// Quest_ScalarDtor @ 0x00403F10 — Quest ~dtor
// IDA: sub_403F10 (0x00403F10); Ghidra: FUN_00403f10
void __fastcall Quest_ScalarDtor(void* ecx, int /*edx*/, BYTE param_1) {
    Quest_SetVTable(ecx);
    if (param_1 & 1) operator_delete(ecx);
}

// Packet_DecryptBuffer @ 0x00404370 — HashTable_CopyEncrypt(param_1, param_2)
// Copia 0x584 bytes de param_2 a un buffer nuevo, lo codifica con XOR (resta 0x23,
// XOR con la tabla DAT_00559050, suma 0xb9) y copia el resultado de vuelta a param_1.
// IDA: Packet_DecryptBuffer (0x00404370)
void __cdecl Packet_DecryptBuffer(void *vparam_1, void *vparam_2) {
    unsigned int *param_1 = (unsigned int*)vparam_1;
    unsigned int *param_2 = (unsigned int*)vparam_2;
    unsigned int *puVar2 = (unsigned int*)operator_new(0x584);
    unsigned int *puVar6 = puVar2;
    for (int iVar3 = 0x161; iVar3 != 0; iVar3--) { *puVar6 = *param_2++; puVar6++; }
    unsigned int uVar4 = 0x583;
    int iVar3 = 0x584;
    do {
        if (uVar4 < 0x583) {
            ((unsigned char*)puVar2)[uVar4] ^= ((unsigned char*)puVar2)[uVar4 + 1];
        }
        unsigned char bVar1 = ((unsigned char*)puVar2)[uVar4] - 0x23;
        ((unsigned char*)puVar2)[uVar4] = bVar1;
        unsigned int uVar5 = uVar4 & 0x8000000fu;
        if ((int)uVar5 < 0) uVar5 = (uVar5 - 1 | 0xfffffff0u) + 1;
        ((unsigned char*)puVar2)[uVar4] = (PacketXorKey16[uVar5] ^ bVar1) + 0xb9;
        uVar4--;
        iVar3--;
    } while (iVar3 != 0);
    puVar6 = puVar2;
    for (iVar3 = 0x161; iVar3 != 0; iVar3--) { *param_1 = *puVar6++; param_1++; }
    operator_delete((unsigned char*)puVar2);
}

int  __cdecl    Cloth_Solve(DWORD *a1);

// sub_402850 @ 0x00402850 (1774 bytes) — input de la ventana de quest del NPC.
// IDA, sacando el ruido anti-tamper del armado del paquete:
//
//   if (MouseX in [450,640) && MouseY in [0,433))  MouseOnWindow = 1;
//   sub_401AF0(This);
//   if (MouseX in [485,605) && MouseY in [355,379) && MouseLButtonPush) {
//       send([C1][05][A2][questIndex][01]);
//       MouseLButtonPush = 0; MouseLButton = 0; PlayBuffer(28, 0, 0);
//   }
//   if (MouseX in [475,499) && MouseY in [395,419) && MouseLButtonPush) {
//       MouseLButtonPush = 0; MouseUpdateTime = 0; MouseUpdateTimeMax = 6;
//       CSQuest::clearQuest(This);
//   }
//   result = MouseLButtonPop;  if (MouseLButtonPop) MouseLButtonPop = 0;
int __cdecl CSQuest_ProceedButton(void *param_1) {
    BYTE* quest = static_cast<BYTE*>(param_1);
    if (Ui::QuestBounds(gWindow.GetRightShift()).Contains((int)MouseX, (int)MouseY))
        MouseOnWindow = 1;                       // MouseOnWindow

    Quest_AnswerHitTest(param_1);

    // Botón de aceptar / continuar la quest.
    if (Ui::QuestProceed(gWindow.GetRightShift()).Contains((int)MouseX, (int)MouseY) &&
        (MouseLButtonPush != 0)) {
        // IDA: sub_402850 (0x00402850).
        // DESVIACION (fix del DLL, Patchs.cpp 0x004028EA): consumir el clic en QUEST_CANCEL sin enviar A2.
        if (*(quest + 0x1c882) == 3) {
            MouseLButtonPush = 0;
            MouseUpdateTime = 0;
            MouseUpdateTimeMax = 6;
            goto closeButton;
        }
        // Mismo paquete que las respuestas del diálogo (ver Quest_SendState en
        // Scene_CharSelect_Nav.cpp): el server sólo lee QuestIndex y avanza el
        // estado él mismo.
        BYTE pkt[5];
        pkt[0] = 0xC1;
        pkt[1] = 0x05;
        pkt[2] = 0xA2;
        pkt[3] = *(quest + 0x1c87a);   // índice de quest actual
        pkt[4] = 0x01;
        gNetwork.Send(pkt, 5);

        MouseLButtonPush = 0;                       // MouseLButtonPush
        MouseLButton = 0;                       // MouseLButton
        PlayBuffer(28, 0, 0);
    }

closeButton:
    // Botón de cerrar.
    if (Ui::QuestClose(gWindow.GetRightShift()).Contains((int)MouseX, (int)MouseY) &&
        (IsClickPushed())) {
        MouseLButtonPush = 0;
        MouseUpdateTime = 0;
        MouseUpdateTimeMax = 6;
        CSQuest_clearQuest(param_1);
    }
    if (MouseLButtonPop != 0) MouseLButtonPop = 0;
    return 1;
}

// ═══════════════════════════════════════════════════════════════════════════════
// BATCH 11 — BMD/SMD model loading + mesh rendering + linked list + quest init
// ═══════════════════════════════════════════════════════════════════════════════

// ClothWidget_Render @ 0x00408FF0 (~43 lines) — BMD mesh render: prepare vertices + draw front/back faces
// __fastcall(ecx=meshObj). Aloca un buffer temporal de vértices (count*0xC), llama a SpringNode_GetPos para transformar
// cada vértice, setea el modo de alpha según los flags de obj+0x14 (0=deshabilitar, 0x1000=alphaTest),
// y después llama dos veces a ClothWidget_EmitQuads, para la cara frontal (textura obj+0xC) y la trasera (textura obj+0x10).
// IDA: sub_408FF0 (0x00408FF0); Ghidra: FUN_00408ff0
void __fastcall ClothWidget_Render(void* param_1) {
    // Port FIEL de IDA `sub_408FF0` — arma el buffer de vértices transformando
    // cada nodo y dibuja las dos caras.
    int *thiz = (int *)param_1;
    if (!thiz) return;
    int cols  = ClothSystem(thiz).Columns;   // +0x28
    int rows  = ClothSystem(thiz).Rows;   // +0x2c
    int count = ClothSystem(thiz).NodeCount;   // +0x30
    ClothNode* nodes = ClothSystem(thiz).Nodes;   // +0x34
    if (cols < 2 || rows < 2 || count <= 0 || !nodes) return;

    float *verts = (float *)operator_new(12 * count);
    if (!verts) return;

    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const int index=c+r*cols;
            SpringNode_GetPos(nodes + index,&verts[3*index]);
            ClothPresentation_Vertex(param_1,index,&verts[3*index]);
        }

    unsigned flags = (unsigned)ClothSystem(thiz).Flags & 0x3000u;                 // +0x14
    if (flags == 0)          GL_ResetState();                      // DisableAlphaBlend
    else if (flags == 0x1000) GL_SetBlendSrcOver('');               // EnableAlphaTest

    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
    float texFront, texBack;
    memcpy(&texFront, &ClothSystem(thiz).FrontTexture, 4);   // +0x0C
    memcpy(&texBack,  &ClothSystem(thiz).BackTexture, 4);   // +0x10
    ClothWidget_EmitQuads(param_1, 0, 1, texFront, verts);
    ClothWidget_EmitQuads(param_1, 0, 0, texBack,  verts);

    operator_delete((unsigned char *)verts);
}

// ClothWidget_EmitQuads @ 0x004090B0 (~54 lines) — BMD mesh: emit quads for one face side
// __thiscall(this=meshObj, param_1=windingOrder, param_2=textureId, param_3=vertexBuf).
// Binds texture, glBegin(GL_QUADS=7), nested loop over rows/cols emitting 4 vertices per quad
// vía ClothWidget_EmitVertex. El orden de winding se invierte según param_1 (0=atrás, 1=adelante).
// IDA: sub_4090B0 (0x004090B0); Ghidra: FUN_004090b0
void __fastcall ClothWidget_EmitQuads(void* ecx, void* /*edx*/, int param_1, float param_2, const float* param_3) {
    // Port FIEL de IDA `sub_4090B0`. `param_2` es un GLfloat que en realidad
    // lleva el ID de textura en sus BITS (IDA: `BindTexture(SLODWORD(t))`),
    // igual que el `t` de sub_4091D0 lleva el índice de fila.
    int *thiz = (int *)ecx;
    if (!thiz || !param_3) return;
    int cols = ClothSystem(thiz).Columns;   // +0x28
    int rows = ClothSystem(thiz).Rows;   // +0x2c
    int texId; memcpy(&texId, &param_2, 4);

    GL_BindTextureSlot(texId);
    BufferedDraw::Begin(BufferedDraw::Primitive::Quads);
    if (param_1) {
        // cara delantera: (c,r) (c+1,r) (c+1,r+1) (c,r+1)
        for (int r = 0; r < rows - 1; ++r)
            for (int c = 0; c < cols - 1; ++c) {
                ClothWidget_EmitVertex(ecx, 0, param_3, c,     (float)r);
                ClothWidget_EmitVertex(ecx, 0, param_3, c + 1, (float)r);
                ClothWidget_EmitVertex(ecx, 0, param_3, c + 1, (float)(r + 1));
                ClothWidget_EmitVertex(ecx, 0, param_3, c,     (float)(r + 1));
            }
    } else {
        // cara trasera: winding invertido — (c,r) (c,r+1) (c+1,r+1) (c+1,r)
        for (int r = 0; r < rows - 1; ++r)
            for (int c = 0; c < cols - 1; ++c) {
                ClothWidget_EmitVertex(ecx, 0, param_3, c,     (float)r);
                ClothWidget_EmitVertex(ecx, 0, param_3, c,     (float)(r + 1));
                ClothWidget_EmitVertex(ecx, 0, param_3, c + 1, (float)(r + 1));
                ClothWidget_EmitVertex(ecx, 0, param_3, c + 1, (float)r);
            }
    }
    BufferedDraw::End();
}

// ClothWidget_EmitVertex @ 0x004091D0 (~21 lines) — BMD mesh: emit single vertex with texcoord
// __thiscall. Calcula la UV desde la posición en la grilla: u = col/(cols-1), v = row/(rows-1), clampeado a 0.99.
// Emite glTexCoord2f + glVertex3f desde el buffer de vértices en param_1 + (row*cols+col)*0xC.
// IDA: sub_4091D0 (0x004091D0); Ghidra: FUN_004091d0
void __fastcall ClothWidget_EmitVertex(void* ecx, void* /*edx*/, const float* param_1, int param_2, float param_3) {
    // Port FIEL de IDA `sub_4091D0`. param_1 = buffer de vértices (stride 12),
    // param_2 = columna, param_3 = fila (llega como float con valor entero).
    int *thiz = (int *)ecx;
    if (!thiz || !param_1) return;
    int cols = ClothSystem(thiz).Columns;   // +0x28
    int rows = ClothSystem(thiz).Rows;   // +0x2c
    int row  = (int)param_3;
    if (cols < 2 || rows < 2) return;

    float v = (float)row / (float)(rows - 1);
    if (v > 0.99f) v = 0.99f;               // IDA clampea a 0.99
    float u = (float)param_2 / (float)(cols - 1);

    const float *vert = param_1 + 3 * (param_2 + row * cols);
    BufferedDraw::TexCoord2f(u, v);
    BufferedDraw::Vertex3f(vert[0], vert[1], vert[2]);
}

// VerletNode_AddToSystem @ 0x00409250 — VerletNode_AddToSystem: allocate node, init, insert into doubly-linked list.
// En this+0x50 está el puntero al centinela de COLA (nodos de 0xc bytes: [0]=datos, [4]=prev, [8]=next). El contador en this+0x48.
// La entrada nueva se inserta al final, justo antes del centinela de cola.
void __cdecl VerletNode_AddToSystem(void *widget, float p1, float p2, float p3, float radius, int boneIdx)
{
    ClothWidget& w = ClothSystem(widget);
    void* raw = operator_new(sizeof(ClothAnchor));
    auto* node = raw ? reinterpret_cast<ClothAnchor*>(ClothAnchor_Ctor(static_cast<DWORD*>(raw))) : nullptr;
    ClothAnchor_SetParams(node,p1,p2,p3,radius,boneIdx);
    auto* entry = static_cast<ClothLink*>(operator_new(sizeof(ClothLink)));
    if (entry) {
        entry->Value = node;
        entry->Previous = nullptr;
        entry->Next = nullptr;
        entry->Previous = w.Tail->Previous;
        w.Tail->Previous->Next = entry;
        entry->Next = w.Tail;
        w.Tail->Previous = entry;
        ++w.AnchorCount;
    }
}

int   __cdecl    Cloth_CollideAnchors(DWORD *thiz);                       // colisión con anclas
void  __fastcall VerletNode_SetTarget(void *a, float b, int c, int d);
void  __fastcall VerletNode_GetPos(void *a, float *b);
void  __fastcall SpringNode_GetPos(void *node, float *out);

// Cloth_Solve @ 0x00408E30 — Cloth_Solve: una iteración del solver.
// Port FIEL de IDA `sub_408E30`.
//   1. Recorre la lista de anclas y refresca su posición de MUNDO desde el
//      hueso al que están atadas (`TransformPosition`). Ese es el bucle que
//      hace que la tela siga al personaje.
//   2. `sub_409310` — colisión de cada nodo contra cada ancla.
//   3. Springs de igualdad (flags & 1).
//   4. Flush de correcciones acumuladas (`sub_407D10`) sobre toda la grilla.
//   5. Springs de rango (flags & 4): si alguno no converge, devuelve 0 para
//      que `sub_408900` vuelva a iterar.
int __cdecl Cloth_Solve(DWORD *a1)
{
  float Position[3];
  float WorldPosition[3];

  // El original no chequea BoneTransform: la tela sólo se crea para entidades
  // con el modelo ya cargado. Guard defensivo — sin él, `Matrix` sería
  // `48*boneIdx` (una dirección de dos dígitos) y el frame moriría en un AV.
  if (!a1 || !ClothSystem(a1).Owner || !ClothSystem(a1).Owner->BoneMatrices)
    return 1;

  // ── 1. anclas → posición de mundo desde el hueso ──────────────────────
  for (ClothLink* entry=ClothSystem(a1).Head->Next;entry!=ClothSystem(a1).Tail && entry;entry=entry->Next) {
    ClothAnchor* anchor=entry->Value;
    VerletNode_GetPos(anchor,Position);
    float v6=Position[0];Position[1]=-Position[1];Position[0]=Position[2];Position[2]=v6;
    OBJECT* owner=ClothSystem(a1).Owner;
    BMD_TransformPosition(static_cast<void*>(AsModel(Models)+owner->Type),
      reinterpret_cast<float*>(owner->BoneMatrices+anchor->Bone),Position,WorldPosition,1);
    VerletNode_SetTarget(anchor,WorldPosition[0],*(int*)&WorldPosition[1],*(int*)&WorldPosition[2]);
  }

  Cloth_CollideAnchors(a1);

  // ── 2. springs de igualdad ────────────────────────────────────────────
  for (int v7 = 0; v7 < ClothSystem(a1).SpringCount; ++v7)
  {
    const ClothSpring& spring = ClothSystem(a1).Springs[v7];
    if ((spring.Flags & 1) != 0)
      Cloth_SpringEqual(reinterpret_cast<uintptr_t>(ClothSystem(a1).Nodes + spring.A), reinterpret_cast<uintptr_t>(ClothSystem(a1).Nodes + spring.B), spring.Rest);
  }

  // ── 3. flush de correcciones ──────────────────────────────────────────
  for (int j = 0; j < (int)ClothSystem(a1).Rows; ++j)
  {
    int v11 = ClothSystem(a1).Columns;
    for (int k = 0; k < v11; ++k)
    {
      VerletSystem_Flush(reinterpret_cast<uintptr_t>(ClothSystem(a1).Nodes + (k + j * v11)));
      v11 = ClothSystem(a1).Columns;
    }
  }

  // ── 4. springs de rango ───────────────────────────────────────────────
  for (int v16 = 0; v16 < ClothSystem(a1).SpringCount; ++v16)
  {
    const ClothSpring& spring = ClothSystem(a1).Springs[v16];
    float range[2];
    memcpy(range, &spring.Minimum, sizeof(range));
    int v14 = spring.B;
    if (v14 >= (int)ClothSystem(a1).Columns
        && (spring.Flags & 4) != 0
        && !Cloth_SpringRange(reinterpret_cast<uintptr_t>(ClothSystem(a1).Nodes + v14), reinterpret_cast<uintptr_t>(ClothSystem(a1).Nodes + spring.A), range))
    {
      return 0;
    }
  }
  return 1;
}

// IDA: Widget_Ctor (0x004093A0)
// Widget_Ctor llama a Widget_CtorBase y después setea la vtable.
void* __fastcall Widget_Ctor(void *param_1)
{
    Widget_CtorBase(param_1);
    // vtable = &PTR_LAB_00552548 — skipped in re-impl
    return param_1;
}

// FUN_004093c0 @ 0x004093C0 (11 bytes)
void __fastcall FUN_004093c0(void *This) {
    ClothSystem(This).VTable = reinterpret_cast<void**>(&PTR_LAB_005524e8);
    ClothWidget_Destruct(This);
}

// SpringMesh_Create @ 0x004093E0 — SpringMesh_Create: builds triangle-mesh spring system from BMD face data.
// Por cada vértice de cara: inicializa la posición del nodo desde el buffer de vértices de huesos (DAT_0584621c), lo marca como fijo si el tipo coincide.
// Por cada arista de cara (3 por triángulo): calcula el largo de reposo vía SpringNode_Delta, marca si es horizontal/vertical,
// y agrega el resorte vía Spring_StoreEdge a this->springs (stride 0x10; na,nb,rest_scaled,rest,flags).
// Layout: this+4=entity, +8=type, +0x14=flags, +0x30=node_count, +0x34=node_array*, +0x38=spring_count,
//         +0x3c=spring_array*, +0x54=slot_index, +0x5c=model_type.
void __cdecl SpringMesh_Create(void *widget, OBJECT* entity, int slot, int type, int radius, int flags)
{
    ClothPresentation_Forget(widget);
    char *thiz = (char*)widget;
    ClothSystem(thiz).Bone  = type;
    ClothSystem(thiz).Owner  = entity;
    static_cast<ClothMeshWidget*>(widget)->MeshIndex = slot;
    ClothSystem(thiz).Flags |= (unsigned int)radius;   // radius repurposed as flag mask

    int model_type = (flags == -1) ? (int)entity->Type : flags;
    static_cast<ClothMeshWidget*>(widget)->ModelType = model_type;

    // model data: DAT_05828d58 + model_type * 0xbc; face list at +0x28
    const BMD* model_base = AsModel(Models) + model_type;
    auto* face_list = reinterpret_cast<ClothModelMesh*>(model_base->Meshs);
    ClothModelMesh* face_entry = face_list + slot;

    // node count from face vertex list header (+4)
    int node_count = (int)face_entry->VertexCount;
    ClothSystem(thiz).NodeCount = node_count;

    // allocate node array: [count_header][node0..nodeN], each node 0x3c bytes
    int *raw = (int*)operator_new(node_count * sizeof(ClothNode) + 4);
    ClothNode* nodes;
    if (raw == NULL) {
        nodes = NULL;
    } else {
        nodes = reinterpret_cast<ClothNode*>(raw + 1);
        *raw  = node_count;
        ClothConstruct(nodes, node_count, SpringNode_Ctor);
    }
    ClothSystem(thiz).Nodes = nodes;

    // spring count from face header (+0xa = short)
    int spring_count = (int)face_entry->TriangleCount;
    ClothSystem(thiz).SpringCount = spring_count * 3;

    // allocate spring array: spring_count * 0x30 bytes
    void *springs = operator_new(spring_count * 0x30);
    ClothSystem(thiz).Springs = static_cast<ClothSpring*>(springs);

    // init node positions from bone vertex buffer
    // buffer de vértices: (float*)&DAT_0584621c, stride de 3 floats por entrada * 15000 por slot
    float *verts = (float*)&DAT_0584621c;
    int vert_base = (int)slot * 15000;
    int *vert_indices = reinterpret_cast<int*>(face_entry->Vertices);  // vertex index list

    for (int i = 0; i < node_count; i++) {
        int vi = vert_base + i;
        float x = verts[vi * 3];
        float y = verts[vi * 3 + 1];
        float z = verts[vi * 3 + 2];
        int pinned = ((int)*(short *)(vert_indices + i * 4) == type) ? 1 : 0;
        SpringNode_SetPos(nodes + i, x, y, z, pinned);
    }

    // build springs from face triangle edges
    int *face_ptr  = reinterpret_cast<int*>(face_entry->Triangles);
    unsigned int sp = 0;
    for (int fi = 0; fi < spring_count; fi++, face_ptr = (int*)((char*)face_ptr + 0x24)) {
        short *tri = (short*)face_ptr;
        for (int ei = 0; ei < 3; ei++) {
            short na = tri[ei + 1];
            short nb = tri[(ei + 1) % 3 + 1];
            uintptr_t pA = reinterpret_cast<uintptr_t>(nodes) + na * sizeof(ClothNode);
            uintptr_t pB = reinterpret_cast<uintptr_t>(nodes) + nb * sizeof(ClothNode);
            float delta[3];
            float dist = SpringNode_Delta((void*)pA, pB, delta);
            float posA[3], posB[3];
            SpringNode_GetPos((void*)pA, posA);
            SpringNode_GetPos((void*)pB, posB);
            BYTE edge_flags = (BYTE)(2 | (fabsf(posA[0] - posB[0]) <= 0.0f ? 4 : 1));
            Spring_StoreEdge(widget, (int)sp, na, nb, dist * 0.5f, dist, edge_flags);
            sp++;
        }
    }
    ClothSystem(thiz).SpringCount = sp;
}

// IDA: sub_409AD0 (0x00409AD0) -- constructor de CPhysicsManager.
// Lo llama el inicializador estatico sub_5133F0 sobre g_PhysicsManager.
// Arma una lista doble con dos nodos centinela de 0xC bytes (+4 prev,
// +8 next): This[2] = cabeza, This[3] = cola, cabeza->next = cola,
// cola->prev = cabeza, This[1] = 0 (cantidad).  La vtable (off_552568) no se
// instala: nadie despacha por ella.  CWsctlc::LogPrintOn es un nullsub.
// IDA: sub_409AD0 (0x00409AD0); Ghidra: FUN_00409ad0
void* __fastcall PhysicsManager_Construct(void* param_1) {
    // Los punteros viven en campos de tamaño puntero (ver PhysicsManagerState):
    // guardarlos en DWORD los truncaba en x64.
    PhysicsManagerState* This = static_cast<PhysicsManagerState*>(param_1);
    PhysicsListNode* head = new PhysicsListNode{};
    PhysicsListNode* tail = new PhysicsListNode{};
    This->Head = head;
    This->Tail = tail;
    head->Next = tail;
    tail->Prev = head;
    This->Count = 0;
    return param_1;
}

// scalar_deleting_destructor_locale @ 0x00409B60 — ~dtor de CPhysicsManager (llama a Locimp_dtor)
void __fastcall scalar_deleting_destructor_locale(intptr_t ecx, int /*edx*/, BYTE param_1) {
    Locimp_dtor((void *)ecx);
    if (param_1 & 1) operator_delete((void *)ecx);
}

// Locimp_dtor @ 0x00409B80 (~39 lines) — destructor de CPhysicsManager (misma vtable
// 0x552568 que PhysicsManager_Construct): vacía la lista y libera los centinelas.
// __fastcall(ecx=this). Setea la vtable, llama a PhysicsManager_Clear (limpia todos los nodos),
// y después libera la cadena de nodos entre la cabeza y la cola, y los propios centinelas.
// Sin portar: el cuerpo de abajo está vacío.
void __fastcall Locimp_dtor(void* param_1) {
    // *param_1 = &PTR_FUN_00552568 (vtable)
    // PhysicsManager_Clear(param_1) — clear all nodes
    // Recorre la cadena head->next y borra cada nodo
    // Re-link head<->tail, count=0
    // delete tail, delete head
}

// PhysicsManager_Clear @ 0x00409D20 (~34 lines) — CPhysicsManager: vacía la lista de nodos
// __fastcall(ecx=this). Itera desde head->next hasta tail, llama a Widget_Release sobre los datos
// de cada nodo y después invoca el destructor vía la vtable. Libera todos los nodos intermedios.
// Sin portar: el cuerpo de abajo está vacío.
// IDA: sub_409D20 (0x00409D20); Ghidra: FUN_00409d20
void __fastcall PhysicsManager_Clear(intptr_t param_1) {
    // Recorre desde (param_1+8)->next hasta llegar al centinela (param_1+0xC):
    //   Widget_Release(*node) — cleanup node data
    //   (*node->vtable[0])(1) — destructor with free
    // Free all intermediate nodes
    // Re-link head<->tail, count=0
}

// LinkedList_DestroyAll @ 0x00409DB0 (110 bytes) — LinkedList: destroy all nodes + sentinels
// Sin callers en el cliente; sólo lo ejercita tests/ListNextPointer.py, que fija
// este layout: cabeza/cola y sus enlaces prev son direcciones de 32 bits
// (enlace32) y el siguiente de cada nodo es un puntero nativo.  Las
// conversiones de enlace32 a puntero quedan explícitas (extensión sin signo).
void __fastcall LinkedList_DestroyAll(int *param_1) {
    BYTE *head = (BYTE *)(uintptr_t)(DWORD)param_1[1];
    BYTE *tail = (BYTE *)(uintptr_t)(DWORD)param_1[2];
    *(int *)((BYTE *)(uintptr_t)(DWORD)*(int *)(tail + 4) + 8) = 0;
    void *pvVar1 = *(void **)(head + 8);
    while (pvVar1 != NULL) {
        void *next = *(void **)(static_cast<BYTE*>(pvVar1) + 8);
        operator_delete(pvVar1);
        pvVar1 = next;
    }
    *(int *)(head + 8) = param_1[2];
    *(int *)(tail + 4) = param_1[1];
    *param_1 = 0;
    if (tail != NULL) operator_delete(tail);
    if (head != NULL) operator_delete(head);
}

// FUN_00409eb0 @ 0x00409EB0 (12 bytes)
void FUN_00409eb0(void) {}

// WidgetB_Ctor @ 0x00409ED0 — WidgetB_Ctor: set vtable + zero fields.
void* __fastcall WidgetB_Ctor(void *param_1)
{
    WidgetB_ZeroFields(param_1);
    // vtable set skipped
    return param_1;
}

// FUN_00409ef0 @ 0x00409EF0 — WidgetC ~dtor
void __fastcall FUN_00409ef0(void* widget, int /*edx*/, BYTE param_1) {
    WidgetB_SetVtable(widget);
    if (param_1 & 1) operator_delete(widget);
}

// WidgetB_SetVtable @ 0x00409F10 — WidgetB_SetVtable: sólo setea el puntero de vtable.
void __fastcall WidgetB_SetVtable(void *param_1)
{
    // vtable = &PTR_FUN_00552574 — skipped in re-impl
    (void)param_1;
}

// ── WidgetB_ZeroFields/ed0/f10/0040a660 — second widget type ctor chain ────────────

// WidgetB_ZeroFields @ 0x00409F20 — WidgetB_ZeroFields: clear 4 fields (+4,+8,+0x18,+0x1c).
void __fastcall WidgetB_ZeroFields(void* widget)
{
    BYTE* param_1 = static_cast<BYTE*>(widget);
    *(short *)(param_1 + 4) = 0;
    *(int *)(param_1 + 8)   = 0;
    *(int *)(param_1 + 0x18) = 0;
    *(int *)(param_1 + 0x1c) = 0;
}

// ShadowVolume_BuildTriangles @ 0x00409F30 (~64 lines) — BMD: build visible triangle list for mesh part
// __thiscall(this=renderCtx, param_1=vertBuf, param_2=meshData, param_3=entityPtr, param_4=skipAlpha).
// Checks entity visibility distance (param_3+0x168 >= threshold). Skips mesh parts at indices
// guardados en param_3+0x58/0x64. Cuenta los triángulos visibles por sub-mesh, aloca el buffer de resultado
// (count * 0x1E), y después llama a ShadowVolume_CullAndExtractEdges por cada sub-mesh para poblar los datos de triángulos.
// Devuelve 1 si lo armó, 0 si la entidad está demasiado lejos o los índices de mesh son inválidos.
// IDA: sub_409F30 (0x00409F30); Ghidra: FUN_00409f30
int __fastcall ShadowVolume_BuildTriangles(void* ecx, void* /*edx*/, int param_1, int param_2, int param_3, char param_4) {
    (void)ecx; (void)param_1; (void)param_2; (void)param_3; (void)param_4;
    // if (*(float*)(param_3+0x168) < umbral) return 0
    // Saltea las sub-meshes en los índices sVar1, sVar2 (de param_3+0x58, +0x64)
    // Count total triangles across valid sub-meshes
    // this+0x18 = 0; this+0x1C = new byte[totalTris * 0x1E]
    // Por cada sub-mesh válida: ShadowVolume_CullAndExtractEdges(this, meshIdx, param_1, triCount, triData)
    // return 1
    return 0;
}

// ShadowVolume_SetLightDirection @ 0x0040A0A0 — prepara la dirección del volumen de sombra.
// IDA: sub_40A0A0 (0x0040A0A0); Ghidra: FUN_0040a0a0
void __fastcall ShadowVolume_SetLightDirection(void *This, int /*edx*/, int param_1, int param_2, int param_3, char param_4) {
    BYTE* context = static_cast<BYTE*>(This);
    *(DWORD *)(context + 0x10) = 0x3cf5c28f;
    *(DWORD *)(context + 0x14) = 0xbf800000;
    *(float *)(context + 0xc) = -1.0f;
    Vec3_Normalize((float *)(context + 0xc));
    int iVar1 = ShadowVolume_BuildTriangles(This, NULL, param_1, param_2, param_3, param_4);
    if (iVar1 != 0) {
        ShadowVolume_BuildGeometry(This, NULL, param_1);
        operator_delete(*(void **)(context + 0x1c));
    }
}

// ShadowVolume_AddEdge @ 0x0040A110 (~25 lines) — BMD: add triangle edge to shadow volume
// __thiscall(this=shadowCtx). Chequea la adyacencia en param_6 + param_4*0x24 + param_5*2 + 0x1A.
// Si la arista es de borde (adj == -1 o la cara adyacente mira hacia atrás), appendea un registro de arista (10 bytes)
// con 3 índices de vértice + 2 índices de vértice de arista al buffer de sombra en this+0x1C.
// IDA: sub_40A110 (0x0040A110); Ghidra: FUN_0040a110
void __fastcall ShadowVolume_AddEdge(void* ecx, void* /*edx*/, short param_1, short param_2, short param_3,
                             int param_4, int param_5, int param_6) {
    (void)ecx; (void)param_1; (void)param_2; (void)param_3;
    (void)param_4; (void)param_5; (void)param_6;
    // int slot = param_6 + param_4 * 0x24
    // short adj = *(short*)(slot + 0x1A + param_5*2)
    // if (adj == -1 || face[adj] mira hacia atrás):
    //   buf = this->shadowBuf + this->shadowCount * 10
    //   buf[0..1] = param_1, buf[2..3] = param_2, buf[4..5] = param_3
    //   buf[6..7] = edgeVtx0, buf[8..9] = edgeVtx1
    //   this->shadowCount++
}

// ShadowVolume_CullAndExtractEdges @ 0x0040A1C0 (~70 lines) — BMD: backface cull + edge extraction for shadow volume
// __thiscall(this=shadowCtx, param_1=meshPartIdx, param_2=vertBuf, param_3=triCount, param_4=triData).
// Por cada triángulo: calcula la normal de la cara vía FaceNormalize y el producto punto con la dirección de la luz (this+0xC..0x14).
// Marca la cara como frontal (0) o trasera (1). Después, por cada triángulo frontal, llama a
// ShadowVolume_AddEdge tres veces (una por arista) para extraer las aristas de silueta del volumen de sombra.
// IDA: sub_40A1C0 (0x0040A1C0); Ghidra: FUN_0040a1c0
void __fastcall ShadowVolume_CullAndExtractEdges(void* ecx, void* /*edx*/, short param_1, int param_2, short param_3, int param_4) {
    (void)ecx; (void)param_1; (void)param_2; (void)param_3; (void)param_4;
    // Por cada triángulo (param_3 iteraciones):
    //   Carga 3 vértices del vertBuf en (vtxIdx + param_1*15000) * 0xC
    //   FaceNormalize(v0, v1, v2, normal)
    //   dot = normal . lightDir (this+0xC,+0x10,+0x14)
    //   face_flag[tri] = (dot < threshold) ? 0 : 1
    // Por cada triángulo frontal:
    //   ShadowVolume_AddEdge(edge0), ShadowVolume_AddEdge(edge1), ShadowVolume_AddEdge(edge2)
}

// ShadowVolume_BuildGeometry @ 0x0040A300 (~110 lines) — BMD: build shadow volume geometry from silhouette edges
// __thiscall(this=shadowCtx, param_1=vertBuf). Allocates output vertex buffer (count * 0x48).
// Por cada arista de silueta: extruye los vértices de la arista en la dirección -luz (VectorMA),
// y arma 6 vértices (2 triángulos) por arista = un quad extruido. La altura se clampea a un mínimo.
// IDA: sub_40A300 (0x0040A300); Ghidra: FUN_0040a300
void __fastcall ShadowVolume_BuildGeometry(void* ecx, void* /*edx*/, intptr_t param_1) {
    (void)ecx; (void)param_1;
    // this->quadCount = 0
    // this->quadBuf = new byte[this->edgeCount * 0x48]
    // Por cada arista de silueta:
    //   v0 = vertBuf[(edge.vtx0 + edge.meshPart*15000) * 0xC]
    //   v1 = vertBuf[(edge.vtx1 + edge.meshPart*15000) * 0xC]
    //   Clamp v0.z, v1.z to minimum height (_DAT_00552584)
    //   extrude0 = v0 + (-height/this->extrudeScale) * lightDir vía VectorMA
    //   extrude1 = v1 + (-height/this->extrudeScale) * lightDir vía VectorMA
    //   Emit 6 vertices: v0, extrude0, v1, v1, extrude0, extrude1
}

// FUN_004236c0 @ 0x004236C0 (90 bytes) — BST node remove (unlink + delete)
// Sin callers en el cliente; lo fija tests/TreeLeafPointer.py: contexto y handle
// nativos, pero los enlaces del nodo (handle, padre, hijos) son de 32 bits.
// Las conversiones de enlace32 a puntero quedan explícitas (extensión sin signo).
void __fastcall FUN_004236c0(void *This, int /*edx*/, int *param_1) {
    BYTE* context = static_cast<BYTE*>(This);
    BYTE* node = (BYTE *)(uintptr_t)(DWORD)*param_1;
    intptr_t iVar1 = (intptr_t)(uintptr_t)(DWORD)*(int *)(node + 0x10);
    if (iVar1 == 0) {
        *(int *)(context + 8) = 0;
    } else if (*(int *)(iVar1 + 8) == *param_1) {
        *(int *)(iVar1 + 8) = 0;
    } else {
        *(int *)(iVar1 + 0xc) = 0;
    }
    *(int *)(context + 4) = *(int *)(context + 4) - 1;
    if (node != NULL) {
        operator_delete(node);
    }
    *param_1 = 0;
}

// FUN_00423c30 @ 0x00423C30 (10 bytes) — disconnect socket context
void FUN_00423c30(void) { CWsctlc_Close(reinterpret_cast<uintptr_t>(SocketClient)); }

// InitGuildWar @ 0x00423DB0 — termina la guerra de guild y recalcula GuildTeam de cada entidad.
// IDA: FUN_00423DB0 (0x00423DB0)
void __cdecl InitGuildWar(void) {
    EnableGuildWar = 0;
    GuildWarIndex = -1;
    GuildWarName[0] = '\0';
    // Re-enable party target markers for all live entities
    unsigned char *puVar3 = (unsigned char*)&AsCharacter(CharactersClient)->GuildTeam;
    char *pPlayer = Hero;
    int iVar4 = 400;
    do {
        if (*(puVar3 - offsetof(CHARACTER, GuildTeam)) != '\0') {
            short sVar1 = AsCharacter(pPlayer)->GuildMarkIndex;
            *puVar3 = 0;
            if ((sVar1 != -1) && (AsCharacter((char*)puVar3 - offsetof(CHARACTER, GuildTeam))->GuildMarkIndex == sVar1))
                *puVar3 = 1;
        }
        puVar3 += CHARACTER_STRIDE;
        iVar4--;
    } while (iVar4 != 0);
}

// CWsctlc_Close @ 0x0043DC90 (11 lines) — NetContext_Disconnect
// Clears connected flag, closes socket, invalidates handle.
// IDA: CWsctlc::Close (0x0043DC90)
void __cdecl CWsctlc_Close(uintptr_t ctx) {
    gNetwork.ResetSessionData();
    SocketClientIsGame = 0; // g_bGameServerConnected
    Platform::GetSocket().Close(*(SOCKET *)(ctx + 8));
    *(int *)(ctx + 8) = -1; // INVALID_SOCKET
}

// FUN_0053cbb0 @ 0x0053CBB0 (18 bytes) — GameGuard class init
void __fastcall FUN_0053cbb0(int *param_1) {
    *param_1 = (int)(intptr_t)&PTR_FUN_0055389c;
    FUN_0053cc00_impl(param_1);
}

// FUN_0053cbd0 @ 0x0053CBD0 — GameGuard ~dtor
void __fastcall FUN_0053cbd0(intptr_t ecx, int /*edx*/, BYTE param_1) {
    FUN_0053cbf0((int *)ecx);
    if (param_1 & 1) operator_delete((void *)ecx);
}

// FUN_0053cbf0 @ 0x0053CBF0 (7 bytes)
void __fastcall FUN_0053cbf0(int *param_1) { *param_1 = (int)(intptr_t)&PTR_FUN_0055389c; }

// -- FUN_0053cc00_impl: helper local --
static void __cdecl FUN_0053cc00_impl(void* param_1) {
    BYTE* fields = static_cast<BYTE*>(param_1);
    *(int *)(fields + 0x14) = 0; *(int *)(fields + 0x18) = 0;
    *(int *)(fields + 0x1c) = 0; *(int *)(fields + 0x20) = 0;
    *(int *)(fields + 4) = 0;    *(int *)(fields + 8) = 0;
    *(int *)(fields + 0xc) = 0;  *(int *)(fields + 0x10) = 0;
    *(int *)(fields + 0x24) = 0; *(int *)(fields + 0x28) = 0;
    *(int *)(fields + 0x2c) = 0; *(int *)(fields + 0x30) = 0;
}
