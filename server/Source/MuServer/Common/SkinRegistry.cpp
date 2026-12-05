#include "SkinRegistry.h"
#include "Utf8Path.h"

#include <cctype>
#include <filesystem>
#include <map>
#include <optional>

// Igual que ChaosRecipes.cpp: sin excepciones, los errores vuelven en parse_result.
#define TOML_EXCEPTIONS 0
#include "tomlplusplus/toml.hpp"

namespace fs = std::filesystem;

namespace
{
	const char* const kClasses[SKIN_CLASSES] = { "dw", "dk", "fe", "mg" };

	std::string Where(const std::string& file, const toml::node& node)
	{
		return file + ":" + std::to_string(node.source().begin.line) + ": ";
	}

	bool CheckKeys(const toml::table& table, std::initializer_list<const char*> allowed, const std::string& where, std::string& error)
	{
		for (const auto& [key, node] : table)
		{
			bool ok = false;

			for (const char* name : allowed)
			{
				ok = ok || key.str() == name;
			}

			if (!ok)
			{
				error = where + "campo desconocido '" + std::string(key.str()) + "'";

				return false;
			}
		}

		return true;
	}

	bool ReadString(const toml::table& table, const char* key, std::string& out, const std::string& where, std::string& error)
	{
		const toml::node* node = table.get(key);

		if (node == nullptr || !node->is_string())
		{
			error = where + "falta '" + key + "' (un texto)";

			return false;
		}

		out = *node->value<std::string>();

		return true;
	}

	bool ReadSkin(const toml::table& table, const std::string& where, SkinDef& def, std::string& error)
	{
		if (!CheckKeys(table, { "key", "kind", "classes", "free" }, where, error) || !ReadString(table, "key", def.Key, where, error))
		{
			return false;
		}

		if (!SkinRegistry_ValidKey(def.Key))
		{
			error = where + "'key' va de 1 a " + std::to_string(SKIN_KEY_SIZE - 1) + " letras: a-z, 0-9, _ y -";

			return false;
		}

		std::string kind = "set";

		if (table.get("kind") != nullptr && !ReadString(table, "kind", kind, where, error))
		{
			return false;
		}

		if (kind == "set")
		{
			def.Kind = SKIN_KIND_SET;
		}
		else if (kind == "wings")
		{
			def.Kind = SKIN_KIND_WINGS;
		}
		else if (kind == "pet")
		{
			def.Kind = SKIN_KIND_PET;
		}
		else if (kind == "weapon")
		{
			def.Kind = SKIN_KIND_WEAPON;
		}
		else
		{
			error = where + "'kind' es \"set\", \"wings\", \"pet\" o \"weapon\"";

			return false;
		}

		if (const toml::node* node = table.get("classes"))
		{
			const toml::array* list = node->as_array();

			if (list == nullptr || list->empty())
			{
				error = where + "'classes' es una lista: [\"dw\", \"dk\", \"fe\", \"mg\"]";

				return false;
			}

			def.ClassMask = 0;

			for (const toml::node& item : *list)
			{
				std::optional<std::string> name = item.value<std::string>();

				int bit = -1;

				for (int n = 0; n < SKIN_CLASSES && name; n++)
				{
					if (*name == kClasses[n])
					{
						bit = n;
					}
				}

				if (bit < 0)
				{
					error = where + "'classes': las clases son dw, dk, fe y mg";

					return false;
				}

				def.ClassMask |= 1 << bit;
			}
		}

		if (const toml::node* node = table.get("free"))
		{
			if (!node->is_boolean())
			{
				error = where + "'free' es true o false";

				return false;
			}

			def.Free = *node->value<bool>();
		}

		return true;
	}

	bool ReadCode(const toml::table& table, const std::string& where, SkinCodeDef& def, std::string& error)
	{
		std::string code;

		if (!CheckKeys(table, { "code", "skins" }, where, error) || !ReadString(table, "code", code, where, error))
		{
			return false;
		}

		def.Code = SkinRegistry_NormalizeCode(code.c_str(), code.size());

		if (def.Code.empty() || def.Code.size() != code.size())
		{
			error = where + "'code' va de 1 a " + std::to_string(SKIN_KEY_SIZE - 1) + " letras: a-z y 0-9";

			return false;
		}

		const toml::node* node = table.get("skins");

		const toml::array* list = node ? node->as_array() : nullptr;

		if (list == nullptr || list->empty())
		{
			error = where + "falta 'skins' (una lista con las claves que desbloquea)";

			return false;
		}

		for (const toml::node& item : *list)
		{
			std::optional<std::string> key = item.value<std::string>();

			if (!key)
			{
				error = where + "'skins' es una lista de claves";

				return false;
			}

			def.Skins.push_back(*key);
		}

		return true;
	}
}

const SkinDef* SkinRegistry::Find(const std::string& key) const
{
	for (const SkinDef& skin : this->Skins)
	{
		if (skin.Key == key)
		{
			return &skin;
		}
	}

	return nullptr;
}

const SkinCodeDef* SkinRegistry::FindCode(const std::string& code) const
{
	for (const SkinCodeDef& def : this->Codes)
	{
		if (def.Code == code)
		{
			return &def;
		}
	}

	return nullptr;
}

std::string SkinRegistry_Path(const std::string& dataDir)
{
	return PathToUtf8(Utf8Path(dataDir) / "Skins" / "Skins.toml");
}

bool SkinRegistry_ValidKey(const std::string& text)
{
	if (text.empty() || text.size() >= SKIN_KEY_SIZE)
	{
		return false;
	}

	for (char c : text)
	{
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
		{
			return false;
		}
	}

	return true;
}

std::string SkinRegistry_NormalizeCode(const char* text, size_t size)
{
	std::string out;

	for (size_t n = 0; n < size && text[n] != 0; n++)
	{
		const char c = (char)std::tolower((unsigned char)text[n]);

		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
		{
			return std::string();
		}

		out += c;
	}

	return (out.size() < SKIN_KEY_SIZE) ? out : std::string();
}

bool SkinRegistry_Load(const std::string& dataDir, SkinRegistry& out, std::string& error)
{
	out = SkinRegistry();

	const std::string path = SkinRegistry_Path(dataDir);

	std::error_code ec;

	if (!fs::is_regular_file(Utf8Path(path), ec))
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

	const toml::table& root = parsed.table();

	for (const auto& [key, node] : root)
	{
		if (key.str() != "skin" && key.str() != "code")
		{
			error = Where(path, node) + "sección desconocida '" + std::string(key.str()) + "' (valen [[skin]] y [[code]])";

			return false;
		}

		const toml::array* list = node.as_array();

		if (list == nullptr)
		{
			error = Where(path, node) + "'" + std::string(key.str()) + "' va como [[" + std::string(key.str()) + "]]";

			return false;
		}

		for (const toml::node& item : *list)
		{
			const toml::table* table = item.as_table();

			const std::string where = Where(path, item);

			if (table == nullptr)
			{
				error = where + "cada entrada es una tabla [[" + std::string(key.str()) + "]]";

				return false;
			}

			if (key.str() == "skin")
			{
				SkinDef def;

				def.Source = where.substr(0, where.size() - 2);

				if (!ReadSkin(*table, where, def, error))
				{
					return false;
				}

				out.Skins.push_back(def);
			}
			else
			{
				SkinCodeDef def;

				def.Source = where.substr(0, where.size() - 2);

				if (!ReadCode(*table, where, def, error))
				{
					return false;
				}

				out.Codes.push_back(def);
			}
		}
	}

	std::map<std::string, std::string> seen;

	for (const SkinDef& skin : out.Skins)
	{
		if (seen.count(skin.Key) != 0)
		{
			error = skin.Source + ": la skin '" + skin.Key + "' ya está en " + seen[skin.Key];

			return false;
		}

		seen[skin.Key] = skin.Source;
	}

	std::map<std::string, std::string> codes;

	for (const SkinCodeDef& code : out.Codes)
	{
		if (codes.count(code.Code) != 0)
		{
			error = code.Source + ": el código '" + code.Code + "' ya está en " + codes[code.Code];

			return false;
		}

		codes[code.Code] = code.Source;

		for (const std::string& key : code.Skins)
		{
			if (out.Find(key) == nullptr)
			{
				error = code.Source + ": el código '" + code.Code + "' desbloquea '" + key + "', que no está en [[skin]]";

				return false;
			}
		}
	}

	return true;
}
