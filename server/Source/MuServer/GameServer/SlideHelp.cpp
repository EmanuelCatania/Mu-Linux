#include "stdafx.h"
#include "SlideHelp.h"
#include "Notice.h"
#include "Util.h"
#include "Utf8Path.h"

#include <filesystem>

// Igual que SkinRegistry.cpp: sin excepciones, los errores vuelven en parse_result.
#define TOML_EXCEPTIONS 0
#include "tomlplusplus/toml.hpp"

CSlideHelp gSlideHelp;

namespace
{
	const char* const kLanguages[MAX_LANGUAGE] = { "Eng", "Spn", "Por" };

	// Segundos hasta el primer texto de una sesión (el 5.2 espera 10).
	const DWORD kFirstDelay = 15;

	std::string Where(const std::string& file, const toml::node& node)
	{
		return file + ":" + std::to_string(node.source().begin.line) + ": ";
	}

	// `key = [mínimo, máximo]`.
	bool ReadRange(const toml::table& table, const char* key, int& low, int& high, const std::string& where, std::string& error)
	{
		const toml::node* node = table.get(key);

		if (node == nullptr)
		{
			return true;
		}

		const toml::array* range = node->as_array();

		if (range == nullptr || range->size() != 2 || !range->get(0)->is_integer() || !range->get(1)->is_integer())
		{
			error = where + "'" + key + "' son dos números: [mínimo, máximo]";

			return false;
		}

		low = (int)*range->get(0)->value<int64_t>();

		high = (int)*range->get(1)->value<int64_t>();

		if (low < 0 || high < low)
		{
			error = where + "'" + key + "': el mínimo no puede ser negativo ni mayor que el máximo";

			return false;
		}

		return true;
	}

	bool ReadMessage(const toml::table& table, const std::string& where, SLIDE_MESSAGE& message, std::string& error)
	{
		for (const auto& [key, node] : table)
		{
			if (key.str() != "level" && key.str() != "account" && key.str() != "notice" && key.str() != "weight" && key.str() != "text")
			{
				error = where + "campo desconocido '" + std::string(key.str()) + "'";

				return false;
			}
		}

		if (!ReadRange(table, "level", message.MinLevel, message.MaxLevel, where, error) || !ReadRange(table, "account", message.MinAccount, message.MaxAccount, where, error))
		{
			return false;
		}

		if (const toml::node* notice = table.get("notice"))
		{
			if (!notice->is_boolean())
			{
				error = where + "'notice' es true o false";

				return false;
			}

			message.Notice = *notice->value<bool>();
		}

		if (const toml::node* weight = table.get("weight"))
		{
			if (!weight->is_integer() || *weight->value<int64_t>() < 1 || *weight->value<int64_t>() > 100)
			{
				error = where + "'weight' va de 1 a 100";

				return false;
			}

			message.Weight = (int)*weight->value<int64_t>();
		}

		const toml::table* text = table.get("text") ? table.get("text")->as_table() : nullptr;

		if (text == nullptr)
		{
			error = where + "falta 'text' = { Eng = \"...\", Spn = \"...\", Por = \"...\" }";

			return false;
		}

		for (const auto& [key, node] : *text)
		{
			int lang = 0;

			while (lang < MAX_LANGUAGE && key.str() != kLanguages[lang])
			{
				lang++;
			}

			if (lang == MAX_LANGUAGE || !node.is_string())
			{
				error = where + "'text." + std::string(key.str()) + "': los idiomas son Eng, Spn y Por, cada uno un texto";

				return false;
			}

			message.Text[lang] = *node.value<std::string>();

			if (message.Text[lang].size() > MAX_MESSAGE_SIZE)
			{
				error = where + "'text." + std::string(key.str()) + "' pasa de " + std::to_string(MAX_MESSAGE_SIZE) + " bytes";

				return false;
			}
		}

		if (message.Text[LANGUAGE_ENGLISH].empty())
		{
			error = where + "falta 'text.Eng'";

			return false;
		}

		return true;
	}

	bool ReadFile(const std::string& path, int& interval, std::vector<SLIDE_MESSAGE>& messages, std::string& error)
	{
		std::error_code ec;

		// Sin el archivo no hay ayuda deslizante: no es un error.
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

		const toml::table& root = parsed.table();

		for (const auto& [key, node] : root)
		{
			if (key.str() == "interval" && node.is_integer())
			{
				interval = (int)*node.value<int64_t>();

				if (interval < 0)
				{
					error = Where(path, node) + "'interval' no puede ser negativo";

					return false;
				}
			}
			else if (key.str() == "message" && node.is_array_of_tables())
			{
				for (const toml::node& item : *node.as_array())
				{
					SLIDE_MESSAGE message;

					if (!ReadMessage(*item.as_table(), Where(path, item), message, error))
					{
						return false;
					}

					messages.push_back(message);
				}
			}
			else
			{
				error = Where(path, node) + "'" + std::string(key.str()) + "': se esperaba interval = <segundos> o [[message]]";

				return false;
			}
		}

		return true;
	}
}

void CSlideHelp::Load(const char* path)
{
	int interval = 60;

	std::vector<SLIDE_MESSAGE> messages;

	std::string error;

	if (!ReadFile(path, interval, messages, error))
	{
		// Un Slide.toml mal escrito no tira el server: quedan los textos de antes.
		LogAdd(LOG_RED, "[SlideHelp] Quedan los textos de antes: %s", error.c_str());

		return;
	}

	this->m_Interval = interval;

	this->m_Messages.swap(messages);
}

void CSlideHelp::OnEnter(LPOBJ lpObj)
{
	lpObj->SlideHelpTick = GetTickCount() - (DWORD)this->m_Interval * 1000 + kFirstDelay * 1000;

	lpObj->SlideHelpLast = -1;
}

void CSlideHelp::SecondProc(LPOBJ lpObj)
{
	if (this->m_Interval == 0 || this->m_Messages.empty() || lpObj->Connected != OBJECT_ONLINE)
	{
		return;
	}

	if (GetTickCount() - lpObj->SlideHelpTick < (DWORD)this->m_Interval * 1000)
	{
		return;
	}

	lpObj->SlideHelpTick = GetTickCount();

	// Los que le tocan a este jugador, sin repetir el último si hay otro.
	std::vector<int> pool;

	for (int n = 0; n < (int)this->m_Messages.size(); n++)
	{
		const SLIDE_MESSAGE& message = this->m_Messages[n];

		if (lpObj->Level >= message.MinLevel && lpObj->Level <= message.MaxLevel && lpObj->AccountLevel >= message.MinAccount && lpObj->AccountLevel <= message.MaxAccount)
		{
			pool.push_back(n);
		}
	}

	if (pool.size() > 1)
	{
		for (size_t n = 0; n < pool.size(); n++)
		{
			if (pool[n] == lpObj->SlideHelpLast)
			{
				pool.erase(pool.begin() + n);

				break;
			}
		}
	}

	if (pool.empty())
	{
		return;
	}

	int total = 0;

	for (int n : pool)
	{
		total += this->m_Messages[n].Weight;
	}

	int roll = GetLargeRand() % total;

	int index = pool[0];

	for (int n : pool)
	{
		index = n;

		if ((roll -= this->m_Messages[n].Weight) < 0)
		{
			break;
		}
	}

	const SLIDE_MESSAGE& message = this->m_Messages[index];

	const int lang = (lpObj->Lang >= 0 && lpObj->Lang < MAX_LANGUAGE && !message.Text[lpObj->Lang].empty()) ? lpObj->Lang : LANGUAGE_ENGLISH;

	lpObj->SlideHelpLast = index;

	gNotice.GCNoticeSend(lpObj->Index, (BYTE)(message.Notice ? SLIDE_NOTICE_SERVER : SLIDE_NOTICE_HELP), "%s", message.Text[lang].c_str());
}
