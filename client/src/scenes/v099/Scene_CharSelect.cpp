// Scene_CharSelect.cpp (0.99)
//
// Selección de personaje de la 0.99.15.  La pantalla se rehízo entera respecto
// de la 0.97k (scenes/v097/Scene_CharSelect.cpp, 0x00523B30):
//
//   - el bosque que cerraba el diorama (dos planos con back1/back2 dentro de
//     Logo05.bmd) dejó de ser geometría: ahora hay un FONDO 2D que se dibuja
//     antes del paso 3D (un paisaje de 640x320 partido en dos texturas, la luna,
//     un banco de nubes y 17 capas de la misma nube que se cruzan con brillo y
//     posición oscilantes);
//   - el modelo de la escena quedó en suelo + pasto + un tronco, y la cámara baja
//     y mira casi horizontal (waypoint 5 de CameraWalk: z 250, pitch -87) para
//     que ese fondo se vea por encima del suelo;
//   - el marco, los paneles y los botones son arte nuevo, con otros tamaños y
//     otras posiciones.  La ventana de crear ya no tiene las flechas de abajo.
//
// Las posiciones, tamaños y UV salen del cliente coreano 0.99B+ (render en
// 0x005C4BB0, marco en 0x005C4A50).  La estructura del dibujo es la de la 0.97k
// y se conserva tal cual: lo que cambia está marcado con "0.99".  Las
// desviaciones propias (pantalla ancha, etiquetas, efectos de alas) son las
// mismas de la v097.
//
// Todo el arte vive en Content/ui/login/v099 (ruta lógica "Logo/v099/"): varios
// archivos se llaman igual que los de la 0.97k y son otra imagen.

#include "stdafx.h"
#include "game/core/CharacterClass.h"
#include "game/entity/EntityName.h"
#include "render/Gfx.h"
#include "app/config/UserSettings.h"
#include "platform/Text.h"
#include "platform/ITimer.h"
#include "scenes/v097/Scene_CharSelect.h"
#include "scenes/v099/Scene_CharSelect.h"
#include "ui/AccountWindow.h"
#include <cmath>

#if MU_VERSION >= MU_VERSION_099

namespace {
constexpr int kBackLeft  = BITMAP_SELECT_BACK_LEFT;
constexpr int kBackRight = BITMAP_SELECT_BACK_RIGHT;
constexpr int kMoon      = BITMAP_SELECT_MOON;
constexpr int kCloudBank = BITMAP_SELECT_CLOUD_BANK;
constexpr int kCloud     = BITMAP_SELECT_CLOUD;

// Un quad del fondo.  DESVIACION (pantalla ancha): el fondo se estira a todo el
// ancho de la ventana, igual que el viewport 3D que tiene encima; en 4:3 el
// factor es 1 y queda la grilla de 640 del original.
void Backdrop(int texture, float x, float y, float w, float h, float u, float v, float uw, float vh)
{
    const float s = (float)gWindow.GetRightShift();
    const float k = (640.0f + 2.0f * s) / 640.0f;
    GL_DrawTexture(texture, x * k - s, y, w * k, h, u, v, uw, vh, '\x01', '\x01');
}

void Gray(float c) { Gfx::Color3f(c, c, c); }

// Fondo del select (0.99B 0x005C4BB0, antes de BeginOpengl).  El orden y los
// colores importan: todo lo que sigue a las dos mitades del paisaje va aditivo,
// así que el brillo de cada capa es su color.
void DrawBackdrop()
{
    const float t = WorldTime;
    const float nubeU = 1.0f, nubeV = 0.9609375f;       // 256x123 en una textura de 256x128

    GL_Begin2D();
    GL_SetBlendSrcOver('\x01');
    Gray(1.0f);
    Backdrop(kBackLeft,    0.0f, 0.0f, 320.0f, 320.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    Backdrop(kBackRight, 320.0f, 0.0f, 320.0f, 320.0f, 0.0f, 0.0f, 1.0f, 1.0f);

    GL_SetBlendAdditive();
    // La luna va espejada en vertical (v baja de 35/64 a 0) y late un píxel.
    Backdrop(kMoon, 300.0f, 90.0f, 45.0f, std::sin(t * 0.001f) + 35.0f, 0.0f, 0.546875f, 0.703125f, -0.546875f);

    float c = std::sin(t * 0.001f) * 0.4f + 0.6f;
    Gray(c);
    Backdrop(kCloudBank, 220.0f, 50.0f, 206.0f, 42.0f, 0.0f, 0.0f, 0.8046875f, 0.65625f);
    Gray(1.0f - c);
    Backdrop(kCloud, 285.0f, 155.0f, 128.0f, 61.5f, 0.0f, 0.0f, nubeU, nubeV);

    c = std::cos(t * 0.001f) * 0.1f + 0.5f;
    Gray(c);
    Backdrop(kCloud, 200.0f, 135.0f, 256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);

    c = std::cos(t * 0.001f) * 0.2f + 0.3f;
    Gray(c);
    Backdrop(kCloud, 200.0f, std::sin(t * 0.0001f) * 5.0f + 190.0f,  256.0f, 123.0f, 0.0f, 0.0f,  nubeU, nubeV);
    Backdrop(kCloud, 140.0f, std::sin(t * 0.0002f) * 10.0f + 220.0f, 256.0f, 123.0f, 1.0f, 0.0f, -nubeU, nubeV);
    Gray(0.5f - c);
    Backdrop(kCloud, 80.0f, 250.0f - std::sin(t * 0.0001f) * 7.0f, 256.0f, 123.0f, 1.0f, 0.0f, -nubeU, nubeV);
    Backdrop(kCloud, 70.0f, 210.0f - std::cos(t * 0.0001f) * 7.0f, 256.0f, 123.0f, 1.0f, 0.0f, -nubeU, nubeV);

    c = std::sin(t * 0.001f) * 0.2f + 0.3f;
    Gray(c);
    Backdrop(kCloud, 280.0f, 220.0f, 256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);
    Backdrop(kCloud, 340.0f - std::sin(t * 0.00001f) * 50.0f, 250.0f - std::sin(t * 0.0001f) * 5.0f,
             256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);
    Gray(0.6f - c);
    Backdrop(kCloud, 220.0f, std::sin(t * 0.0001f) * 7.0f + 250.0f, 256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);

    c = std::sin(t * 0.002f) * 0.2f + 0.5f;
    Gray(c);
    Backdrop(kCloud, 200.0f, std::sin(t * 0.0001f) * 5.0f + 190.0f, 256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);

    c = (std::sin(t * 0.002f) + 1.0f) * 0.2f;
    Gray(c);
    const float lento = std::sin(t * 0.0001f);
    Backdrop(kCloud, lento * 200.0f + 100.0f, lento * 5.0f + 250.0f, 256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);
    Backdrop(kCloud, 300.0f - std::sin(t * 0.00005f) * 200.0f, 270.0f - lento * 5.0f,
             256.0f, 123.0f, 0.0f, 0.0f, nubeU, nubeV);

    Gray(0.3f);
    Backdrop(kCloud,  20.0f, 170.0f - std::sin(t * 0.0002f) * 10.0f, 256.0f, 123.0f, 0.0f, 0.0f,  nubeU, nubeV);
    Backdrop(kCloud, 450.0f, std::sin(t * 0.0002f) * 10.0f + 180.0f, 256.0f, 123.0f, 0.0f, 0.0f,  nubeU, nubeV);
    Backdrop(kCloud,  10.0f, 130.0f - lento * 5.0f, 256.0f, 123.0f, 1.0f, 0.0f, -nubeU, nubeV);
    Backdrop(kCloud, 480.0f, lento * 5.0f + 130.0f, 256.0f, 123.0f, 1.0f, 0.0f, -nubeU, nubeV);

    Gray(1.0f);
    GL_ResetState();
    GL_End2D();
}
}



// Devuelve 1 en el byte bajo si hay que presentar el frame.

// Iluminación del select: el mismo pulso de la 0.97k (0.99B 0x005C4BB0).
// DESVIACION: preparar también en SIM, antes de capturar el equipo. El draw
// vuelve a evaluar el pulso y el hover con su WorldTime y restaura su estado.
void SceneCharSelect_PrepareLighting()
{
    const float pulse=(float)((float10)sin((double)WorldTime *
        (double)0.002f) * (float10)0.2f + (float10)0.9f);
    // El slot de creación usa DWORD con sentinel -1; IDA lo compara con signo.
    const float brightness=(int)DAT_005616b0>=0 ? 0.2f : pulse;
    if (g_ObjectBucketGrid[0].Head) {
        OBJECT &hover=*AsObject(g_ObjectBucketGrid[0].Head);
        hover.Light[0]=hover.Light[1]=hover.Light[2]=brightness;
        hover.BlendMeshLight=brightness;
    }
    for (int slot=0;slot<5;++slot) {
        OBJECT &o=((CHARACTER *)CharactersClient)[slot].Object;
        const float light=slot==SelectedHero || slot==SelectedCharacter ?
            1.0f : brightness*0.5f;
        o.Light[0]=o.Light[1]=o.Light[2]=light;
    }
}

int Scene_CharSelect(void)
{
    float     fVar1;
    byte      bVar2;
    uint3     uVar6 = 0;
    int       iVar4, iVar7, iVar9;
    char     *pcVar5;
    uint      uVar8;
    bool      bVar10;
    float10   fVar11;
    ulonglong uVar12;
    undefined4 uVar13;
    tagSIZE   tStack_68;
    float     local_70, fStack_5c, fStack_54;
    int       local_6c;
    undefined4 uStack_58;
    CHAR      aCStack_50[32];
    float     afStack_30[12];

    if (CharSelectSceneInitialized == '\0')
        return (uint)uVar6 << 8;

    if (0x32 < CurrentProtocolState) {
        FogEnable = 0;
        DAT_07e11d6e = 0;
        // 0.99: el fondo va primero; el paso 3D se dibuja encima (la pantalla ya
        // viene limpia del bucle principal y el 2D no escribe profundidad).
        DrawBackdrop();
        // 0x3f800000 son los bits de 1.0f, no la magnitud.
        Gfx::ClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        GL_BeginViewport(0, 0, 0x280, 0x1e0);
        Camera_BuildMouseRay(MouseX, MouseY, (float *)&DAT_083a4110);

        SceneCharSelect_PrepareLighting();

        Terrain_Render();   // Terrain_Render

        _DAT_07abf138 = 1.0f;
        _DAT_07abf13c = 0.9f;
        _DAT_07abf140 = 0.8f;

        // La selección de preview se publica al terminar el paso lógico.

        // La luz ya está preparada; se conserva la corrección de altura legacy.
        iVar4 = SelectedHero;
        iVar9 = SelectedCharacter;
        iVar7 = 0;
        _DAT_0055a7c0 = 0;
        do {
            CHARACTER* preview = AsCharacter(CharactersClient) + iVar7;
            if (preview->Helper.Type == 0x333)
                preview->Object.Position[2] = 20.0f;
            iVar7++;
        } while (iVar7 < 5);

        Entity_RenderAll_3D();

        // Orbital particles for selected char
        if ((SelectedHero != -1) && (((char*)CharactersClient)[SelectedHero * CHARACTER_STRIDE] != '\0')) {
            GL_SetBlendAdditive();   // Frame_UpdateTimer
            uVar12  = (unsigned int)(*(float*)&WorldTime);
            local_6c = (int)((longlong)((ulonglong)(uint)((int)uVar12 >> 0x1f) << 0x20 | uVar12 & 0xffffffff) % 0xe10);
            local_70 = (float)local_6c * 0.1f;
            Effect_DrawRing(0x4f1, (float *)(CharactersClient + SelectedHero * CHARACTER_STRIDE + 0x10),
                         0x420c0000, 0x425c0000, 0x43160000,  local_70, 0, 0.0f);
            Effect_DrawRing(0x4f1, (float *)(CharactersClient + SelectedHero * CHARACTER_STRIDE + 0x10),
                         0x420c0000, 0x425c0000, 0x43160000, -local_70, 0, 0.0f);
        }

        RenderBugs();                    // Entity_Render_Sprites
        // MEJORA DEL DLL (no esta en IDA): el binario solo llama RenderBlurs en
        // 0x00523D80; el DLL (Patchs.cpp RenderBlurs_RenderCharacterScene)
        // agrega RenderJoints + RenderEffects para dibujar el efecto de las alas.
        ItemDrop_Render();
        EffectPool_RenderAll();            // RenderEffects (0x0046BBA0)
        Trail_RenderAll();
        GL_SetBlendSrcOver('\x01');              // GL_SetMode(1)
        GL_BindTextureSlot(0x15);
        Gfx::Color4f(1.0f, 1.0f, 1.0f, 0.8f);
        GL_BeginSprite();                    // SkillEffect_Render_2
        Render_DrawSpritePool();                    // Portal_Render
        RenderParticles();                    // ItemDrop_Render_2
        Gfx::PopMatrix();
        // DESVIACION: antialiasing y nitidez opcionales sobre la imagen 3D.
        Gfx::PostProcess(gUserSettings.GetAntialiasing(), gUserSettings.SharpnessAmount());
        GL_Begin2D();                    // GL_SetupOrtho2D
        Gfx::Color3f(1.0f, 1.0f, 1.0f);
        GL_SetBlendSrcOver('\x01');
        GL_ResetState();

        // ── Etiquetas de nombre (sin ventana de crear) ───────────────────────
        if (DAT_005616b0 == -1) {
            GL_SetBlendSrcOver('\x01');
            Gfx::Color3f(1.0f, 1.0f, 1.0f);
            iVar9 = 0;
            pcVar5 = (char*)CharactersClient;
            do {
                if (pcVar5[iVar9] != '\0') {
                    // ── fStack_5c/uStack_58/fStack_54 del decomp son 3 locales separadas que MSVC
                    // no garantiza contiguas; Camera_ProjectWorldToScreen lee [0]/[1]/[2], así que
                    // se usa un array contiguo posBuf[3].
                    float posBuf[3];
                    posBuf[0] = *(float *)(pcVar5 + iVar9 + 0x10);
                    posBuf[1] = *(float *)(pcVar5 + iVar9 + 0x14);
                    // DESVIACION (Fase 4): se sube la etiqueta sobre la altura original para
                    // que las alas, que sobresalen de la cabeza, no la tapen. Va en unidades
                    // del mundo para que escale con la distancia de cada personaje.
                    constexpr float kLabelLift = 70.0f;
                    posBuf[2] = *(float *)(pcVar5 + iVar9 + 0x18) + 190.0f + kLabelLift;
                    fStack_5c = posBuf[0];
                    uStack_58 = *(undefined4 *)&posBuf[1];
                    fStack_54 = posBuf[2];
                    // ── Camera_ProjectWorldToScreen escribe un int: se usa un int local para la
                    // proyección (en el decomp local_70 era float y se leía como float→int).
                    int nameProjY = 0;
                    Camera_ProjectWorldToScreen(posBuf, &local_6c, &nameProjY);
                    bVar2 = AsCharacter(CharactersClient + iVar9)->CtlCode;
                    // Color by class/flags
                    if      (bVar2 & 1)    { SetBackgroundTextColor = 0x8000ffff; m_dwTextColor = 0xff000000; }
                    else if (bVar2 & 0x12) { SetBackgroundTextColor = 0x80ffff00; m_dwTextColor = 0xff000000; }
                    else if (bVar2 & 4)    { SetBackgroundTextColor = 0x80ffffff; m_dwTextColor = 0xff000000; }
                    else if (bVar2 & 8)    { SetBackgroundTextColor = 0x80ff0000; m_dwTextColor = 0xff000000; }
                    else                   { SetBackgroundTextColor = 0x80000000; m_dwTextColor = 0xffffc8b4; }
                    // Name (top, bold font) — IDA L194-198: sprintf(String, "%s", entity+449)
                    gFont.SelectFont((HDC)(uintptr_t)gFont.GetTextDC(), (HGDIOBJ)gFont.GetFont(FONT_BOLD));
                    {
                        const char* charName = EntityName::Get((BYTE*)CharactersClient + iVar9);
                        crt_sprintf(aCStack_50, DAT_00561a30, charName);
                    }
                    iVar4 = Platform::TextLength(aCStack_50);
                    gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), aCStack_50, iVar4, &tStack_68);
                    // MeasureText mide en píxeles de la ventana y nameProjY está en la grilla
                    // de 640: el alto se pasa a la grilla igual que el ancho. Sin esto el
                    // nombre quedaba tantos píxeles más arriba como escala la resolución.
                    const int nameHeight = (int)(((uint)tStack_68.cy * 0x280) / gWindow.GetWidth());
                    UI_RenderText(local_6c - (uint)((tStack_68.cx / 2) * 0x280) / gWindow.GetWidth(),
                                 (nameProjY - nameHeight) + -3,
                                 aCStack_50, (LPSIZE)0x0, '\0', 3);
                    // Class name + level (bottom, normal font) — IDA L202-209:
                    //   sprintf(String, "%s %d",
                    //           ClassNameTable + 300 * ((klass & 7) + 4 * (klass >> 3)),
                    //           level)
                    // klass byte at entity+0x1bc (444): DW=0, DK=1, ELF=2, MG=3, SM=8, BK=9, ME=10
                    SetBackgroundTextColor = 0x80000000; m_dwTextColor = 0xffffffff;
                    gFont.SelectFont((HDC)(uintptr_t)gFont.GetTextDC(), (HGDIOBJ)gFont.GetFont(FONT_NORMAL));
                    {
                        BYTE klass = ((BYTE*)CharactersClient)[FieldAddress(iVar9, &AsCharacter(iVar9)->Class)];
                        WORD lvl   = AsCharacter((BYTE*)CharactersClient + iVar9)->Level;
                        int  cidx  = (klass & 7) + 4 * (klass >> 3);
                        // 0.97k tiene DW/DK/ELF/MG y evolved SM/BK/ME (no DL).
                        static const char* kClassNames[16] = {
                            /* 0 */ "Dark Wizard",
                            /* 1 */ "Dark Knight",
                            /* 2 */ "Fairy Elf",
                            /* 3 */ "Magic Gladiator",
                            /* 4 */ "Soul Master",
                            /* 5 */ "Blade Knight",
                            /* 6 */ "Muse Elf",
                            /* 7 */ "",
                            /* 8.. */ "", "", "", "", "", "", "", ""
                        };
                        const char* cn = CharacterClass_IsDarkLord(klass) ? CharacterClass_Name(klass) : kClassNames[cidx & 0xF];
                        crt_sprintf(aCStack_50, "%s %d", cn, (int)lvl);
                    }
                    iVar4 = Platform::TextLength(aCStack_50);
                    gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), aCStack_50, iVar4, &tStack_68);
                    UI_RenderText(local_6c - (uint)((tStack_68.cx / 2) * 0x280) / gWindow.GetWidth(),
                                 nameProjY, aCStack_50, (LPSIZE)0x0, '\0', 0);
                    pcVar5 = (char*)CharactersClient;
                }
                iVar9 += CHARACTER_STRIDE;
            } while (iVar9 < 5 * CHARACTER_STRIDE);
        }

        // ── Warning text ──────────────────────────────────────────────────────
        if (m_bAccountBlockItem != '\0') {
            SetBackgroundTextColor = 0x80ffff00; m_dwTextColor = 0xff000000;
            gFont.SelectFont((HDC)(uintptr_t)gFont.GetTextDC(), (HGDIOBJ)gFont.GetFont(FONT_NORMAL));
            iVar9 = Platform::TextLength((LPCSTR)GlobalText[436]);
            gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), (LPCSTR)GlobalText[436], iVar9, &tStack_68);
            UI_RenderText(0x140 - ((uint)(tStack_68.cx * 0x280) / gWindow.GetWidth() >> 1), 0x14a,
                         (LPCSTR)GlobalText[436], (LPSIZE)0x0, '\0', 0);
            iVar9 = Platform::TextLength((LPCSTR)GlobalText[437]);
            gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), (LPCSTR)GlobalText[437], iVar9, &tStack_68);
            UI_RenderText(0x140 - ((uint)(tStack_68.cx * 0x280) / gWindow.GetWidth() >> 1), 0x15c,
                         (LPCSTR)GlobalText[437], (LPSIZE)0x0, '\0', 0);
        }

        // ── Server info text (bottom right, blue) ─────────────────────────────
        SetBackgroundTextColor = 0x80000000; m_dwTextColor = 0xff67bfdf;
        gFont.SelectFont((HDC)(uintptr_t)gFont.GetTextDC(), (HGDIOBJ)gFont.GetFont(FONT_NORMAL));
        iVar9 = Platform::TextLength((LPCSTR)&szHealthWarning1);
        gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), (LPCSTR)&szHealthWarning1, iVar9, &tStack_68);
        UI_RenderText(0x1b8 - ((uint)(tStack_68.cx * 0x280) / gWindow.GetWidth() >> 1), 0x186,
                     (LPCSTR)&szHealthWarning1, (LPSIZE)0x0, '\0', 0);
        iVar9 = Platform::TextLength((LPCSTR)&szHealthWarning2);
        gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), (LPCSTR)&szHealthWarning2, iVar9, &tStack_68);
        UI_RenderText(0x1b8 - ((uint)(tStack_68.cx * 0x280) / gWindow.GetWidth() >> 1), 0x19a,
                     (LPCSTR)&szHealthWarning2, (LPSIZE)0x0, '\0', 0);
        iVar9 = Platform::TextLength((LPCSTR)&szHealthWarning3);
        gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), (LPCSTR)&szHealthWarning3, iVar9, &tStack_68);
        UI_RenderText(0x1b8 - ((uint)(tStack_68.cx * 0x280) / gWindow.GetWidth() >> 1), 0x1ae,
                     (LPCSTR)&szHealthWarning3, (LPSIZE)0x0, '\0', 0);

        GL_End2D();
        GL_PopMatrixAll();

        // ── Create character panel (states 0x1b..0x1c) ────────────────────────
        if ((0x1a < LoginSubState) && (LoginSubState < 0x1d)) {
            GL_BeginViewport(0, 0, 0x280, 0x1e0);
            GL_Begin2D();
            GL_SetBlendSrcOver('\x01');
            Gfx::Color3f(1.0f, 1.0f, 1.0f);

            iVar9 = DAT_005616a4;
            uVar8 = 2;
            iVar4 = 5;
            pcVar5 = (char*)CharactersClient;
            do {
                if ((*pcVar5 != '\0') && (0xdb < *(ushort*)&AsCharacter(pcVar5)->Level))
                    uVar8 = 3;
                pcVar5 += CHARACTER_STRIDE;
            } while (--iVar4 != 0);

            // 0.99: ventana de 240x256 + pie de 240x35, 30 más abajo que el ancla.
            local_6c = DAT_005616a4;
            (void)local_6c; (void)uVar8;
            GL_DrawTexture(0x16, 200.0f, (float)(iVar9 + 30), 240.0f, 256.0f, 0.0f, 0.0f, 0.9375f, 1.0f, '\x01', '\x01');
            GL_DrawTexture(0x17, 200.0f, (float)(iVar9 + 286), 240.0f, 35.0f, 0.0f, 0.0f, 0.9375f, 0.546875f, '\x01', '\x01');

            // Flechas de clase: se iluminan con el botón apretado encima, y la
            // que no tiene adónde ir queda tapada con negro al 80 %.
            fVar1 = (float)(iVar9 + 257);
            local_70 = fVar1;
            if ((((0x105 < MouseX) && (MouseX < 0x119)) && ((DWORD)(int)fVar1 <= MouseY)) &&
                ((MouseY < (DWORD)(iVar9 + 277)) && (MouseLButton != '\0')))
            {
                GL_DrawTexture(0x1a, 262.0f, (float)(int)fVar1, 19.0f, 20.0f, 0.0f, 0.0f, 0.59375f, 0.625f, '\x01', '\x01');
            }
            if (CharacterCreate_Prev((int)(DAT_07abf20c & 0xff)) < 0) {
                Gfx::Color4f(0.0f, 0.0f, 0.0f, 0.8f);
                GL_DrawRect(262.0f, (float)(int)local_70, 19.0f, 20.0f);
                GL_SetBlendSrcOver('\x01');
                Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
            }
            if (((0x166 < MouseX) && (MouseX < 0x17a)) &&
                (((DWORD)(int)fVar1 <= MouseY) && ((MouseY < (DWORD)(iVar9 + 277)) && (MouseLButton != '\0'))))
            {
                GL_DrawTexture(0x1b, 359.0f, (float)(int)fVar1, 19.0f, 20.0f, 0.0f, 0.0f, 0.59375f, 0.625f, '\x01', '\x01');
            }
            if (CharacterCreate_Next((int)(DAT_07abf20c & 0xff)) < 0) {
                Gfx::Color4f(0.0f, 0.0f, 0.0f, 0.8f);
                GL_DrawRect(359.0f, (float)(int)local_70, 19.0f, 20.0f);
                Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
            }

            GL_SetBlendSrcOver('\x01');
            // Cancelar (0x18, izquierda) y aceptar (0x19, derecha): sólo el resalte.
            fVar1 = (float)(iVar9 + 283);
            local_70 = fVar1;
            if ((((0x102 < MouseX) && (MouseX < 0x13d)) && ((DWORD)(int)fVar1 <= MouseY)) &&
                (MouseY < (DWORD)(iVar9 + 306)))
            {
                GL_DrawTexture(0x18, 259.0f, (float)(int)fVar1, 58.0f, 23.0f, 0.0f, 0.0f, 0.90625f, 0.71875f, '\x01', '\x01');
            }
            if (((0x142 < MouseX) && (MouseX < 0x17d)) &&
                (((DWORD)(int)fVar1 <= MouseY) && (MouseY < (DWORD)(iVar9 + 306))))
            {
                GL_DrawTexture(0x19, 323.0f, (float)(int)fVar1, 58.0f, 23.0f, 0.0f, 0.0f, 0.90625f, 0.71875f, '\x01', '\x01');
            }

            gFont.SelectFont((HDC)(uintptr_t)gFont.GetTextDC(), (HGDIOBJ)gFont.GetFont(FONT_NORMAL));
            InputTextWidth = 0x49;
            // El slot en creación es DWORD con -1 de centinela: se compara con signo.
            if ((int)DAT_005616b0 >= 0)
                UI_RenderInputField(0x122, iVar9 + 235, 0);
            // 0.99: el nombre de la clase va centrado entre las dos flechas.
            {
                const char* className = CharacterClass_Name((BYTE)(DAT_07abf20c & 0xff));
                gFont.MeasureText((HDC)(uintptr_t)gFont.GetTextDC(), className, Platform::TextLength(className), &tStack_68);
                UI_RenderText(0x140 - ((uint)(tStack_68.cx * 0x280) / gWindow.GetWidth() >> 1), iVar9 + 265,
                             className, (LPSIZE)0x0, '\0', 0);
            }

            GL_End2D();
            GL_PopMatrixAll();

            // Cara 3D de la clase elegida, en el hueco de la ventana.
            if (-1 < iVar9 + 30) {
                DAT_005597c4 = 0;
                fVar11 = (float10)sin((double)WorldTime * (double)0.002f);
                CameraFOV = 10.0f;
                DAT_083a42b8 = 0; DAT_083a42bc = 0; DAT_083a42c0 = 0;   // CameraAngle = {0,0,0}
                fVar11 = fVar11 * (float10)0.2f + (float10)1.0f;
                _DAT_07abf138 = (float)fVar11;
                _DAT_07abf13c = (float)(fVar11 * (float10)0.8f);
                _DAT_07abf140 = (float)(fVar11 * (float10)0.5f);
                Matrix_BuildFromEuler((float *)&DAT_083a42b8, afStack_30);   // AngleMatrix(CameraAngle, matrix)
                // La entrada in1={-8,-800,79} y la salida de VectorIRotate van en arrays
                // contiguos y la salida se lee reinterpretando los bits float (IDA-fiel).
                {
                    float camIn[3]  = { -8.0f, -800.0f, 79.0f };   // in1
                    float camOut[3];                                // VectorIRotate out
                    Vector_InverseRotate(camIn, afStack_30, camOut);        // VectorIRotate(in1, matrix, out)
                    _DAT_083a42d4 = camOut[0] + _DAT_07abf060;      // CameraPosition[0]
                    DAT_083a42b8 = 0xc2b40000;                      // CameraAngle[0] = -90.0
                    _DAT_083a42d8 = camOut[1] + _DAT_07abf064;      // CameraPosition[1]
                    _DAT_083a42dc = camOut[2] + _DAT_07abf068;      // CameraPosition[2]
                }
                GL_BeginViewport(0x11b, iVar9 + 0x8b, 0x4a, 0x4f);
                // _DAT_07abf0?? están tipados `float`: se asignan los valores (5.0f / 1.0f),
                // no los bit-patterns 0x40a00000 / 0x3f800000.
                // Escala y ángulos del preview preparados en el paso lógico.
                _DAT_07abf138 = 0.8f; _DAT_07abf13c = 0.8f; _DAT_07abf140 = 0.8f;
                RenderCharacter((undefined4 *)&CharacterView, (undefined4 *)&CharacterView, (undefined4 *)0x0);
                GL_PopMatrixAll();
                DAT_005597c4 = 1;
            }
        }

        // ── Bottom panels / buttons ───────────────────────────────────────────
        GL_BeginViewport(0, 0, 0x280, 0x1e0);
        // Reset entity[0] world pos
        Hero = (char*)CharactersClient;
        pcVar5 = (char*)CharactersClient;
        pcVar5[0x10] = '\0'; pcVar5[0x11] = '\0'; pcVar5[0x12] = '\0'; pcVar5[0x13] = '\0';
        pcVar5[0x14] = '\0'; pcVar5[0x15] = '\0'; pcVar5[0x16] = '\0'; pcVar5[0x17] = '\0';
        GL_Begin2D();

        if (DAT_005616b0 == -1) {
            GL_SetBlendSrcOver('\x01');
            // Check if any slot is empty
            bVar10 = false;
            iVar9 = 5;
            pcVar5 = (char*)CharactersClient;
            do {
                if (*pcVar5 == '\0') bVar10 = true;
                pcVar5 += CHARACTER_STRIDE;
            } while (--iVar9 != 0);

            // Create button brightness
            // Los uVar* del decomp eran uint con bit-patterns (0x3f800000 = 1.0f,
            // 0x3f000000 = 0.5f); glColor3f espera floats: se usan literales float.
            float fR, fG, fB;
            if (bVar10) { fR = fG = fB = 1.0f; }
            else         { fR = fG = fB = 0.5f; }
            Gfx::Color3f(fR, fG, fB);

            // 0.99: la estatua que sostiene el cartel de crear (172x148).
            iVar9 = DAT_005616a4;
            local_6c = DAT_005616a4;
            GL_DrawTexture(0x10, 234.0f, (float)(iVar9 + 30), 172.0f, 148.0f, 0.0f, 0.0f, 0.671875f, 0.578125f, '\x01', '\x01');
            local_70 = (float)(iVar9 + 0x88);
            // El resalte sólo aparece si queda algún slot libre, como el botón.
            if (bVar10 && ((0x107 < MouseX) && (MouseX < 0x178)) &&
                (((DWORD)(int)local_70 <= MouseY) && (MouseY < (DWORD)(iVar9 + 0x9f))))
            {
                GL_DrawTexture(0x11, 264.0f, (float)(int)local_70, 112.0f, 23.0f, 0.0f, 0.0f, 0.875f, 0.71875f, '\x01', '\x01');
            }

            bVar10 = (SelectedHero == -1);
            // Delete char button brightness (literales float, igual que arriba)
            if (bVar10) { fR = fG = fB = 0.5f; }
            else         { fR = fG = fB = 1.0f; }
            Gfx::Color3f(fR, fG, fB);

            // Left/right navigation arrows
            // DESVIACION (Fase 4, pantalla ancha): los brazos DELETE y OK se pegan
            // al marco, que va en los bordes de la ventana (s unidades de más).
            const int s = gWindow.GetRightShift();
            // 0.99: brazos de 179x61 con su botón de 60x18.
            fVar1 = (float)DAT_005616a8;
            local_70 = (float)((int)fVar1 + 0x14 - s);
            GL_DrawTexture(0x12, (float)(int)local_70, 132.0f, 179.0f, 61.0f, 0.0f, 0.0f, 0.69921875f, 0.953125f, '\x01', '\x01');
            local_70 = (float)((int)fVar1 + 0x7b - s);
            if ((((!bVar10) && ((int)local_70 <= (int)MouseX)) && ((int)MouseX < (int)fVar1 + 0xb7 - s)) &&
                ((0x91 < MouseY) && (MouseY < 0xa4)))
            {
                GL_DrawTexture(0x13, (float)(int)local_70, 146.0f, 60.0f, 18.0f, 0.0f, 0.0f, 0.9375f, 0.5625f, '\x01', '\x01');
            }

            iVar9 = -(int)DAT_005616a8;
            local_70 = (float)(iVar9 + 0x1b8 + s);
            GL_DrawTexture(0x14, (float)(int)local_70, 132.0f, 179.0f, 61.0f, 0.0f, 0.0f, 0.69921875f, 0.953125f, '\x01', '\x01');
            local_70 = (float)(iVar9 + 0x1c8 + s);
            if (((!bVar10) && ((int)local_70 <= (int)MouseX)) &&
                (((int)MouseX < iVar9 + 0x204 + s) && ((0x91 < MouseY) && (MouseY < 0xa4))))
            {
                GL_DrawTexture(0x15, (float)(int)local_70, 146.0f, 60.0f, 18.0f, 0.0f, 0.0f, 0.9375f, 0.5625f, '\x01', '\x01');
            }
        }

        // ── Final subsystems ──────────────────────────────────────────────────
        CharScene_RenderFrame();   // CharSelect_UpdateInput
        AccountWindow::Render();
        RenderErrorMessage();   // Chat_Render
        Scene_MapTick();   // UI_Render
        UI_RenderNotices();   // StatusBar_Render
        if ((g_bUseChatListBox == 1) || (SceneFlag != 5))
            UI_RenderChatLogOverlay();   // Mouse_Render
        UI_UpdateFpsCounter();
        RenderHelpWindow();
        Cursor_Render();
        RenderInfomation3D();
        GL_End2D();
        uVar13 = GL_PopMatrixAll();
        return ((uint)uVar13 & 0xFFFFFF00u) | 1u;
    }
    return (uint)uVar6 << 8;
}

#endif // MU_VERSION >= MU_VERSION_099
