#include "ItemSets.h"
#include "Utf8Path.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>

#define TOML_EXCEPTIONS 0
#include "tomlplusplus/toml.hpp"

namespace fs = std::filesystem;

namespace
{
	const char* const kFile = "Sets.toml";

	struct OptionKey
	{
		int Option;
		const char* Key;
	};

	const OptionKey kOptionKeys[] = {
		{ ITEM_SET_OPTION_STRENGTH, "strength" },
		{ ITEM_SET_OPTION_AGILITY, "agility" },
		{ ITEM_SET_OPTION_ENERGY, "energy" },
		{ ITEM_SET_OPTION_VITALITY, "vitality" },
		{ ITEM_SET_OPTION_MIN_DAMAGE, "min_damage" },
		{ ITEM_SET_OPTION_MAX_DAMAGE, "max_damage" },
		{ ITEM_SET_OPTION_MAGIC_DAMAGE_PCT, "magic_damage_pct" },
		{ ITEM_SET_OPTION_ATTACK_RATE_PCT, "attack_rate_pct" },
		{ ITEM_SET_OPTION_DEFENSE, "defense" },
		{ ITEM_SET_OPTION_MAX_LIFE, "max_life" },
		{ ITEM_SET_OPTION_MAX_MANA, "max_mana" },
		{ ITEM_SET_OPTION_MAX_AG, "max_ag" },
		{ ITEM_SET_OPTION_AG_RECOVERY, "ag_recovery" },
		{ ITEM_SET_OPTION_CRITICAL_RATE, "critical_rate" },
		{ ITEM_SET_OPTION_CRITICAL_DAMAGE, "critical_damage" },
		{ ITEM_SET_OPTION_EXCELLENT_RATE, "excellent_rate" },
		{ ITEM_SET_OPTION_EXCELLENT_DAMAGE, "excellent_damage" },
		{ ITEM_SET_OPTION_SKILL_DAMAGE, "skill_damage" },
		{ ITEM_SET_OPTION_DOUBLE_DAMAGE_RATE, "double_damage_rate" },
		{ ITEM_SET_OPTION_IGNORE_DEFENSE_RATE, "ignore_defense_rate" },
		{ ITEM_SET_OPTION_SHIELD_DEFENSE_PCT, "shield_defense_pct" },
	};

	const char* const kStatKeys[4] = { "strength", "agility", "energy", "vitality" };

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

	// Entero opcional; sin la clave queda `out` como estaba.
	bool ReadInt(const toml::table& table, const char* key, int minValue, int maxValue, int& out, const std::string& where, std::string& error)
	{
		const toml::node* node = table.get(key);

		if (node == nullptr)
		{
			return true;
		}

		const std::optional<int64_t> value = node->value<int64_t>();

		if (!value || !node->is_integer() || *value < minValue || *value > maxValue)
		{
			error = Where(where, *node) + "'" + key + "' tiene que ser un entero de " + std::to_string(minValue) + " a " + std::to_string(maxValue);

			return false;
		}

		out = (int)*value;

		return true;
	}

	int OptionByKey(std::string_view key)
	{
		for (const OptionKey& entry : kOptionKeys)
		{
			if (key == entry.Key)
			{
				return entry.Option;
			}
		}

		return -1;
	}

	// { strength = 10 } o { max_life = 50, max_mana = 50 }: las opciones de una
	// tabla, ordenadas por número de opción.
	bool ReadOptions(const toml::node& node, size_t maxOptions, std::vector<ItemSetOption>& out, const std::string& file, std::string& error)
	{
		const toml::table* table = node.as_table();

		if (table == nullptr)
		{
			error = Where(file, node) + "se esperaba una tabla de opciones, como { strength = 10 }";

			return false;
		}

		std::map<int, int> byOption;

		for (const auto& [key, value] : *table)
		{
			const int option = OptionByKey(key.str());

			if (option < 0)
			{
				error = Where(file, value) + "opción de set desconocida '" + std::string(key.str()) + "'";

				return false;
			}

			const std::optional<int64_t> amount = value.value<int64_t>();

			if (!amount || !value.is_integer() || *amount < 1 || *amount > 1000)
			{
				error = Where(file, value) + "'" + std::string(key.str()) + "' tiene que ser un entero de 1 a 1000";

				return false;
			}

			byOption[option] = (int)*amount;
		}

		if (byOption.empty() || byOption.size() > maxOptions)
		{
			error = Where(file, node) + "van de 1 a " + std::to_string(maxOptions) + " opciones";

			return false;
		}

		for (const auto& [option, amount] : byOption)
		{
			ItemSetOption entry;

			entry.Option = option;

			entry.Value = amount;

			out.push_back(entry);
		}

		return true;
	}

	bool ReadPiece(const toml::node& node, ItemSetPiece& out, const std::string& file, std::string& error)
	{
		const toml::table* table = node.as_table();

		if (table == nullptr)
		{
			error = Where(file, node) + "cada pieza es una tabla: { item = [sección, índice], stat = \"strength\" }";

			return false;
		}

		const std::string where = Where(file, node);

		if (!CheckKeys(*table, { "item", "stat" }, where, error))
		{
			return false;
		}

		const toml::array* item = table->get_as<toml::array>("item");

		const std::optional<int64_t> section = (item != nullptr && item->size() == 2) ? item->get(0)->value<int64_t>() : std::nullopt;

		const std::optional<int64_t> index = (item != nullptr && item->size() == 2) ? item->get(1)->value<int64_t>() : std::nullopt;

		if (!section || !index || *section < 0 || *section > 15 || *index < 0 || *index > 511)
		{
			error = where + "'item' tiene que ser [sección, índice] de Item.txt";

			return false;
		}

		out.Section = (int)*section;

		out.Index = (int)*index;

		out.Stat = ITEM_SET_STAT_NONE;

		if (const toml::node* stat = table->get("stat"))
		{
			const std::optional<std::string> name = stat->value<std::string>();

			for (int n = 0; name && n < 4; n++)
			{
				if (*name == kStatKeys[n])
				{
					out.Stat = n;
				}
			}

			if (out.Stat == ITEM_SET_STAT_NONE)
			{
				error = Where(file, *stat) + "'stat' vale \"strength\", \"agility\", \"energy\" o \"vitality\"";

				return false;
			}
		}

		return true;
	}

	bool ReadSet(const toml::table& table, ItemSetDef& def, const std::string& file, std::string& error)
	{
		def.Source = file + ":" + std::to_string(table.source().begin.line);

		const std::string where = def.Source + ": ";

		if (!CheckKeys(table, { "id", "name", "pieces", "tiers", "full" }, where, error))
		{
			return false;
		}

		if (!ReadInt(table, "id", ITEM_SET_FIRST_ID, ITEM_SET_LAST_ID, def.Id, file, error))
		{
			return false;
		}

		if (def.Id == 0)
		{
			error = where + "falta 'id'";

			return false;
		}

		const std::optional<std::string> name = table["name"].value<std::string>();

		if (!name || name->empty() || name->size() >= ITEM_SET_NAME_SIZE)
		{
			error = where + "'name' es un texto de 1 a " + std::to_string(ITEM_SET_NAME_SIZE - 1) + " bytes";

			return false;
		}

		def.Name = *name;

		const toml::array* pieces = table.get_as<toml::array>("pieces");

		if (pieces == nullptr || pieces->size() < 2 || pieces->size() > ITEM_SET_MAX_PIECES)
		{
			error = where + "'pieces' lleva de 2 a " + std::to_string(ITEM_SET_MAX_PIECES) + " piezas";

			return false;
		}

		for (const toml::node& node : *pieces)
		{
			ItemSetPiece piece;

			if (!ReadPiece(node, piece, file, error))
			{
				return false;
			}

			for (const ItemSetPiece& other : def.Pieces)
			{
				if (other.Section == piece.Section && other.Index == piece.Index)
				{
					error = Where(file, node) + "la pieza está repetida en el set";

					return false;
				}
			}

			def.Pieces.push_back(piece);
		}

		if (const toml::node* tiers = table.get("tiers"))
		{
			const toml::array* list = tiers->as_array();

			// Con N piezas distintas hay a lo sumo N - 1 escalones (2 ... N).
			if (list == nullptr || list->size() > ITEM_SET_MAX_TIERS || list->size() > def.Pieces.size() - 1)
			{
				error = Where(file, *tiers) + "'tiers' es una lista con un escalón por cantidad de piezas, desde 2 (a lo sumo " + std::to_string(ITEM_SET_MAX_TIERS) + " y no más que piezas - 1)";

				return false;
			}

			for (const toml::node& node : *list)
			{
				std::vector<ItemSetOption> options;

				if (!ReadOptions(node, ITEM_SET_TIER_OPTIONS, options, file, error))
				{
					return false;
				}

				def.Tiers.push_back(options);
			}
		}

		if (const toml::node* full = table.get("full"))
		{
			const toml::array* list = full->as_array();

			if (list == nullptr || list->size() > ITEM_SET_FULL_OPTIONS)
			{
				error = Where(file, *full) + "'full' es una lista de hasta " + std::to_string(ITEM_SET_FULL_OPTIONS) + " opciones: [ { critical_rate = 5 }, { strength = 25 } ]";

				return false;
			}

			for (const toml::node& node : *list)
			{
				std::vector<ItemSetOption> options;

				if (!ReadOptions(node, 1, options, file, error))
				{
					return false;
				}

				def.Full.push_back(options[0]);
			}
		}

		if (def.Tiers.empty() && def.Full.empty())
		{
			error = where + "el set no da nada: faltan 'tiers' y 'full'";

			return false;
		}

		return true;
	}

	bool ReadGenerate(const toml::table& table, ItemSetData& out, const std::string& file, std::string& error)
	{
		const std::string where = Where(file, table);

		if (!CheckKeys(table, { "skill", "luck", "option", "bonus10" }, where, error))
		{
			return false;
		}

		if (const toml::node* skill = table.get("skill"))
		{
			const std::optional<bool> value = skill->value<bool>();

			if (!value || !skill->is_boolean())
			{
				error = Where(file, *skill) + "'skill' es true o false";

				return false;
			}

			out.Skill = *value;
		}

		if (!ReadInt(table, "luck", 0, 100, out.LuckRate, file, error) || !ReadInt(table, "bonus10", 0, 100, out.Bonus10Rate, file, error))
		{
			return false;
		}

		if (const toml::node* option = table.get("option"))
		{
			const toml::array* list = option->as_array();

			int total = 0;

			for (size_t n = 0; list != nullptr && list->size() == 3 && n < 3; n++)
			{
				const std::optional<int64_t> value = list->get(n)->value<int64_t>();

				if (!value || *value < 0 || *value > 10000)
				{
					total = 10001;

					break;
				}

				out.OptionRate[n] = (int)*value;

				total += (int)*value;
			}

			if (list == nullptr || list->size() != 3 || total > 10000)
			{
				error = Where(file, *option) + "'option' son tres tasas sobre 10000 (opción +4, +8 y +12) que no suman más de 10000";

				return false;
			}
		}

		return true;
	}

	bool ReadDrop(const toml::table& table, ItemSetData& out, const std::string& file, std::string& error)
	{
		const std::string where = Where(file, table);

		if (!CheckKeys(table, { "monsters", "chaos_castle" }, where, error))
		{
			return false;
		}

		if (const toml::node* monsters = table.get("monsters"))
		{
			const toml::array* list = monsters->as_array();

			if (list == nullptr)
			{
				error = Where(file, *monsters) + "'monsters' es una lista: [ { class = 216, rate = 25 } ]";

				return false;
			}

			for (const toml::node& node : *list)
			{
				const toml::table* entry = node.as_table();

				ItemSetMonsterDrop drop;

				drop.Class = -1;

				drop.Rate = -1;

				if (entry == nullptr || !CheckKeys(*entry, { "class", "rate" }, Where(file, node), error) || !ReadInt(*entry, "class", 0, 65535, drop.Class, file, error) || !ReadInt(*entry, "rate", 0, 100, drop.Rate, file, error))
				{
					if (error.empty())
					{
						error = Where(file, node) + "se esperaba { class = N, rate = % }";
					}

					return false;
				}

				if (drop.Class < 0 || drop.Rate < 0)
				{
					error = Where(file, node) + "faltan 'class' y 'rate'";

					return false;
				}

				for (const ItemSetMonsterDrop& other : out.Monsters)
				{
					if (other.Class == drop.Class)
					{
						error = Where(file, node) + "el monstruo " + std::to_string(drop.Class) + " está repetido";

						return false;
					}
				}

				out.Monsters.push_back(drop);
			}
		}

		if (const toml::node* castle = table.get("chaos_castle"))
		{
			const toml::array* list = castle->as_array();

			bool ok = list != nullptr && list->size() == ITEM_SET_CHAOS_CASTLES;

			for (size_t n = 0; ok && n < ITEM_SET_CHAOS_CASTLES; n++)
			{
				const std::optional<int64_t> value = list->get(n)->value<int64_t>();

				ok = value && *value >= 0 && *value <= 100;

				if (ok)
				{
					out.ChaosCastleRate[n] = (int)*value;
				}
			}

			if (!ok)
			{
				error = Where(file, *castle) + "'chaos_castle' son seis porcentajes, uno por castillo";

				return false;
			}
		}

		return true;
	}
}

const char* ItemSets_OptionKey(int option)
{
	for (const OptionKey& entry : kOptionKeys)
	{
		if (entry.Option == option)
		{
			return entry.Key;
		}
	}

	return nullptr;
}

const char* ItemSets_StatKey(int stat)
{
	return (stat >= 0 && stat < 4) ? kStatKeys[stat] : nullptr;
}

std::string ItemSets_Path(const std::string& dataDir)
{
	return PathToUtf8(Utf8Path(dataDir) / "Items" / kFile);
}

bool ItemSets_Exists(const std::string& dataDir)
{
	std::error_code ec;

	return fs::is_regular_file(Utf8Path(dataDir) / "Items" / kFile, ec);
}

bool ItemSets_Load(const std::string& dataDir, ItemSetData& out, std::string& error)
{
	out = ItemSetData();

	error.clear();

	if (!ItemSets_Exists(dataDir))
	{
		return true;
	}

	const std::string file = ItemSets_Path(dataDir);

	toml::parse_result parsed = toml::parse_file(file);

	if (!parsed)
	{
		const toml::parse_error& e = parsed.error();

		error = file + ":" + std::to_string(e.source().begin.line) + ": " + std::string(e.description());

		return false;
	}

	const toml::table& root = parsed.table();

	if (!CheckKeys(root, { "generate", "drop", "set" }, file + ": ", error))
	{
		return false;
	}

	if (const toml::node* generate = root.get("generate"))
	{
		if (generate->as_table() == nullptr || !ReadGenerate(*generate->as_table(), out, file, error))
		{
			if (error.empty())
			{
				error = Where(file, *generate) + "'generate' es una tabla";
			}

			return false;
		}
	}

	if (const toml::node* drop = root.get("drop"))
	{
		if (drop->as_table() == nullptr || !ReadDrop(*drop->as_table(), out, file, error))
		{
			if (error.empty())
			{
				error = Where(file, *drop) + "'drop' es una tabla";
			}

			return false;
		}
	}

	std::set<int> ids;

	std::map<int, int> owner;          // sección * 512 + índice -> id del set

	if (const toml::node* sets = root.get("set"))
	{
		const toml::array* list = sets->as_array();

		if (list == nullptr)
		{
			error = Where(file, *sets) + "'set' es una lista de tablas ([[set]])";

			return false;
		}

		for (const toml::node& node : *list)
		{
			const toml::table* table = node.as_table();

			ItemSetDef def;

			if (table == nullptr || !ReadSet(*table, def, file, error))
			{
				if (error.empty())
				{
					error = Where(file, node) + "cada [[set]] es una tabla";
				}

				return false;
			}

			if (!ids.insert(def.Id).second)
			{
				error = def.Source + ": el set " + std::to_string(def.Id) + " está repetido";

				return false;
			}

			// Un ítem es de un solo set: el ítem ancient no dice cuál.
			for (const ItemSetPiece& piece : def.Pieces)
			{
				const int key = (piece.Section * 512) + piece.Index;

				if (owner.count(key) != 0)
				{
					error = def.Source + ": el ítem " + std::to_string(piece.Section) + "," + std::to_string(piece.Index) + " ya es del set " + std::to_string(owner[key]);

					return false;
				}

				owner[key] = def.Id;
			}

			out.Sets.push_back(def);
		}
	}

	return true;
}
