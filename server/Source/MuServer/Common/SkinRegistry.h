#pragma once

// Skins (0.97.51): cambian cómo se ve el personaje, no sus estadísticas.
//
// Hay dos tipos:
//   - Los sets del juego (las armaduras de Item.txt, secciones 7..11).  No se
//     declaran: se desbloquean para la cuenta al equiparse el set completo,
//     hasta el nivel (+N) con el que se completó, y cada color de Glow
//     Crystal con el que esté teñido el set entero.
//   - Las de Data/Skins/Skins.toml, cuyos modelos están en el cliente, en
//     Content/skin/<key>/.  Un set (las 5 piezas), unas alas, un pet (el
//     modelo del Angel o del Imp puestos, o de la montura que diga su
//     skin.toml) o un arma (el modelo de las armas
//     puestas de su categoría; la categoría la decide el cliente).  Se
//     desbloquean con un código (o están libres para todos).
//
// Data/Skins/Skins.toml:
//
//   [[skin]]
//   key     = "ssj4"          carpeta del cliente: Content/skin/ssj4/ (a-z, 0-9, _ y -)
//   kind    = "set"           "set", "wings", "pet" o "weapon"
//   classes = ["dk", "dw"]    las clases que la pueden usar: dw, dk, fe, mg; sin la clave, todas
//   free    = true            libre para todos (sin la clave, sólo con un código)
//
//   [[code]]
//   code  = "navidad2025"     lo que se escribe para canjearlo (a-z y 0-9; no distingue mayúsculas)
//   skins = ["santa"]         las skins que desbloquea
//
// Un código se canjea una vez por cuenta.

#include <string>
#include <vector>

#define SKIN_KEY_SIZE 16               // con el 0 final: hasta 15 letras
#define SKIN_WEAPON_MAX_LEVEL 11      // +N visual más alto de un arma de skin

// Set del juego: el bit 0 de la máscara de colores (los colores van del 1 al
// 24) marca que se completó con todas las piezas excelentes.
#define SKIN_EXCELLENT_BIT 1u
#define SKIN_CLASSES 4                 // DW, DK, FE, MG
#define SKIN_CLASS_ALL ((1 << SKIN_CLASSES) - 1)

enum eSkinKind
{
	SKIN_KIND_NONE = 0,
	SKIN_KIND_GAME_SET = 1,            // un set del juego (sus 5 piezas)
	SKIN_KIND_SET = 2,                 // un set de Content/skin
	SKIN_KIND_WINGS = 3,               // unas alas de Content/skin
	SKIN_KIND_PET = 4,                 // un pet de Content/skin
	SKIN_KIND_WEAPON = 5,              // un arma de Content/skin
	SKIN_KIND_GAME_WEAPON = 6,         // un arma o escudo del juego (secciones 0..6)
};

struct SkinDef
{
	std::string Key;

	int Kind = SKIN_KIND_SET;

	int ClassMask = SKIN_CLASS_ALL;    // bit = clase (0 DW, 1 DK, 2 FE, 3 MG)

	bool Free = false;

	std::string Source;                // archivo:línea, para los mensajes de error
};

struct SkinCodeDef
{
	std::string Code;                  // en minúsculas

	std::vector<std::string> Skins;

	std::string Source;
};

struct SkinRegistry
{
	std::vector<SkinDef> Skins;

	std::vector<SkinCodeDef> Codes;

	const SkinDef* Find(const std::string& key) const;

	const SkinCodeDef* FindCode(const std::string& code) const;
};

std::string SkinRegistry_Path(const std::string& dataDir);

// true si `text` es una clave de skin válida (1 a 15 de a-z, 0-9, _ y -).
bool SkinRegistry_ValidKey(const std::string& text);

// Lo que se escribe para un código, en minúsculas; vacío si no es válido
// (1 a 15 de a-z y 0-9, sin distinguir mayúsculas).
std::string SkinRegistry_NormalizeCode(const char* text, size_t size);

// Sin el archivo no hay skins agregadas (y no es error).  Falla si una clave se
// repite, un código desbloquea una skin que no está o un campo no es válido.
bool SkinRegistry_Load(const std::string& dataDir, SkinRegistry& out, std::string& error);
