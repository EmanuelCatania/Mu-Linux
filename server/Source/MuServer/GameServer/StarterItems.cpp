#include "stdafx.h"
#include "StarterItems.h"
#include "DSProtocol.h"
#include "ItemManager.h"
#include "Util.h"
#include "Utf8Path.h"

#include <filesystem>

// Igual que SlideHelp.cpp: sin excepciones, los errores vuelven en parse_result.
#define TOML_EXCEPTIONS 0
#include "tomlplusplus/toml.hpp"

CStarterItems gStarterItems;

namespace
{
	// El orden es el de OBJECTSTRUCT::Class.  Las que pasan de MAX_CLASS son de
	// versiones más nuevas: se aceptan en el archivo y no le tocan a nadie.
	const char* const kClasses[] = { "DW", "DK", "FE", "MG", "DL" };

	const int kClassCount = (int)(sizeof(kClasses) / sizeof(kClasses[0]));

	std::string Where(const std::string& file, const toml::node& node)
	{
		return file + ":" + std::to_string(node.source().begin.line) + ": ";
	}

	// Entero opcional entre `low` y `high`.
	bool ReadInt(const toml::table& table, const char* key, int low, int high, int& value, const std::string& where, std::string& error)
	{
		const toml::node* node = table.get(key);

		if (node == nullptr)
		{
			return true;
		}

		if (!node->is_integer() || *node->value<int64_t>() < low || *node->value<int64_t>() > high)
		{
			error = where + "'" + key + "' va de " + std::to_string(low) + " a " + std::to_string(high);

			return false;
		}

		value = (int)*node->value<int64_t>();

		return true;
	}

	bool ReadBool(const toml::table& table, const char* key, bool& value, const std::string& where, std::string& error)
	{
		const toml::node* node = table.get(key);

		if (node == nullptr)
		{
			return true;
		}

		if (!node->is_boolean())
		{
			error = where + "'" + key + "' es true o false";

			return false;
		}

		value = *node->value<bool>();

		return true;
	}

	bool ReadItem(const toml::table& table, const std::string& where, STARTER_ITEM& item, std::string& error)
	{
		for (const auto& [key, node] : table)
		{
			if (key.str() != "item" && key.str() != "level" && key.str() != "skill" && key.str() != "luck" && key.str() != "option" && key.str() != "excellent" && key.str() != "durability")
			{
				error = where + "campo desconocido '" + std::string(key.str()) + "'";

				return false;
			}
		}

		const toml::array* id = table.get("item") ? table.get("item")->as_array() : nullptr;

		if (id == nullptr || id->size() != 2 || !id->get(0)->is_integer() || !id->get(1)->is_integer())
		{
			error = where + "falta 'item' = [sección, índice]";

			return false;
		}

		item.Section = (int)*id->get(0)->value<int64_t>();

		item.Type = (int)*id->get(1)->value<int64_t>();

		if (item.Section < 0 || item.Section >= MAX_ITEM_SECTION || item.Type < 0 || item.Type >= MAX_ITEM_TYPE_EX)
		{
			error = where + "'item': la sección va de 0 a " + std::to_string(MAX_ITEM_SECTION - 1) + " y el índice de 0 a " + std::to_string(MAX_ITEM_TYPE_EX - 1);

			return false;
		}

		return ReadInt(table, "level", 0, 15, item.Level, where, error)
			&& ReadBool(table, "skill", item.Skill, where, error)
			&& ReadBool(table, "luck", item.Luck, where, error)
			&& ReadInt(table, "option", 0, 7, item.Option, where, error)
			&& ReadInt(table, "excellent", 0, 63, item.Excellent, where, error)
			&& ReadInt(table, "durability", 0, 255, item.Durability, where, error);
	}

	bool ReadPack(const toml::table& table, const std::string& where, STARTER_PACK& pack, std::string& error)
	{
		for (const auto& [key, node] : table)
		{
			if (key.str() != "name" && key.str() != "classes" && key.str() != "items")
			{
				error = where + "campo desconocido '" + std::string(key.str()) + "'";

				return false;
			}
		}

		if (const toml::node* name = table.get("name"))
		{
			if (!name->is_string())
			{
				error = where + "'name' es un texto";

				return false;
			}

			pack.Name = *name->value<std::string>();
		}

		if (const toml::node* node = table.get("classes"))
		{
			const toml::array* classes = node->as_array();

			if (classes == nullptr)
			{
				error = where + "'classes' es una lista: [\"DW\", \"DK\", \"FE\", \"MG\"]";

				return false;
			}

			for (const toml::node& entry : *classes)
			{
				int index = 0;

				const std::string value = entry.is_string() ? *entry.value<std::string>() : std::string();

				while (index < kClassCount && value != kClasses[index])
				{
					index++;
				}

				if (index == kClassCount)
				{
					error = where + "'classes': las clases son DW, DK, FE, MG y DL";

					return false;
				}

				if (index < MAX_CLASS)
				{
					pack.Class[index] = true;
				}
			}
		}
		else
		{
			for (int n = 0; n < MAX_CLASS; n++)
			{
				pack.Class[n] = true;
			}
		}

		const toml::array* items = table.get("items") ? table.get("items")->as_array() : nullptr;

		if (items == nullptr)
		{
			error = where + "falta 'items' = [ { item = [sección, índice], ... }, ... ]";

			return false;
		}

		if (items->size() > MAX_STARTER_PACK_ITEM)
		{
			error = where + "un pack lleva hasta " + std::to_string(MAX_STARTER_PACK_ITEM) + " ítems";

			return false;
		}

		for (const toml::node& entry : *items)
		{
			STARTER_ITEM item;

			if (!entry.is_table())
			{
				error = where + "cada ítem va entre llaves: { item = [sección, índice] }";

				return false;
			}

			if (!ReadItem(*entry.as_table(), where, item, error))
			{
				return false;
			}

			pack.Items.push_back(item);
		}

		return true;
	}

	bool ReadFile(const std::string& path, std::vector<STARTER_PACK>& packs, std::string& error)
	{
		std::error_code ec;

		// Sin el archivo no hay ítems iniciales: no es un error.
		if (!std::filesystem::is_regular_file(Utf8Path(path), ec))
		{
			return true;
		}

		toml::parse_result parsed = toml::parse_file(path);

		if (!parsed)
		{
			const toml::parse_error& e = parsed.error();

			error = path + ":" + std::to_string(e.source().begin.line) + ": " + std::string(e.description());

			return false;
		}

		for (const auto& [key, node] : parsed.table())
		{
			if (key.str() != "pack" || !node.is_array_of_tables())
			{
				error = Where(path, node) + "'" + std::string(key.str()) + "': se esperaba [[pack]]";

				return false;
			}

			for (const toml::node& entry : *node.as_array())
			{
				STARTER_PACK pack;

				if (!ReadPack(*entry.as_table(), Where(path, entry), pack, error))
				{
					return false;
				}

				packs.push_back(pack);
			}
		}

		if (packs.size() > MAX_STARTER_PACK)
		{
			error = path + ": hay " + std::to_string(packs.size()) + " packs y el máximo es " + std::to_string(MAX_STARTER_PACK);

			return false;
		}

		return true;
	}
}

void CStarterItems::Load(const char* path)
{
	std::vector<STARTER_PACK> packs;

	std::string error;

	if (!ReadFile(path, packs, error))
	{
		// Un StarterItems.toml mal escrito no tira el server: quedan los packs de antes.
		LogAdd(LOG_RED, "[StarterItems] Quedan los packs de antes: %s", error.c_str());

		return;
	}

	this->m_Packs.swap(packs);
}

void CStarterItems::Give(LPOBJ lpObj)
{
	if (lpObj->Class < 0 || lpObj->Class >= MAX_CLASS)
	{
		return;
	}

	for (const STARTER_PACK& pack : this->m_Packs)
	{
		if (!pack.Class[lpObj->Class])
		{
			continue;
		}

		for (const STARTER_ITEM& item : pack.Items)
		{
			const int index = GET_ITEM(item.Section, item.Type);

			ITEM_INFO info;

			if (gItemManager.GetInfo(index, &info) == 0)
			{
				LogAdd(LOG_RED, "[StarterItems] El pack '%s' pide el item %d,%d, que no existe", pack.Name.c_str(), item.Section, item.Type);

				continue;
			}

			// 0xEB: el ítem va derecho al inventario.  Con durabilidad 0 queda
			// la que le toca por nivel y opciones.
			GDCreateItemSend(lpObj->Index, 0xEB, 0, 0, index, (BYTE)item.Level, (BYTE)item.Durability, (BYTE)(item.Skill ? 1 : 0), (BYTE)(item.Luck ? 1 : 0), (BYTE)item.Option, -1, (BYTE)item.Excellent);
		}
	}
}
