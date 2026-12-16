#include "stdafx.h"
#include "Message.h"
#include "ReadScript.h"
#include "Util.h"

CMessage gMessage;

CMessage::CMessage()
{
	memset(this->m_DefaultMessage, 0, sizeof(this->m_DefaultMessage));

	for (int i = 0; i < MAX_LANGUAGE; i++)
	{
		this->m_MessageInfo[i].clear();
	}
}

CMessage::~CMessage()
{

}

void CMessage::Load(const char* path, int lang)
{
	if (lang < 0 || lang >= MAX_LANGUAGE)
	{
		ErrorMessageBox("Invalid language number on Message::Load: %d", lang);

		return;
	}

	CReadScript* lpReadScript = new CReadScript;

	if (lpReadScript == NULL)
	{
		ErrorMessageBox(READ_SCRIPT_ALLOC_ERROR, path);

		return;
	}

	if (!lpReadScript->Load(path))
	{
		ErrorMessageBox(READ_SCRIPT_FILE_ERROR, path);

		delete lpReadScript;

		return;
	}

	this->m_MessageInfo[lang].clear();

	try
	{
		eTokenResult token;

		while (true)
		{
			token = lpReadScript->GetToken();

			if (token == TOKEN_END || token == TOKEN_END_SECTION)
			{
				break;
			}

			MESSAGE_INFO info;

			info.Index = lpReadScript->GetNumber();

			strcpy_s(info.Message, lpReadScript->GetAsString());

			this->m_MessageInfo[lang].insert(std::pair<int, MESSAGE_INFO>(info.Index, info));
		}
	}
	catch (...)
	{
		ErrorMessageBox(lpReadScript->GetError());
	}

	delete lpReadScript;
}

// Mensajes agregados después de una versión publicada. Un Data/ viejo puede no
// tenerlos: en Docker y Pterodactyl Data/ es un volumen que no se pisa al
// actualizar la imagen. Sin esto el jugador veía "Could not find message".
// Mismo texto que Message_<idioma>.txt, en el orden de LANGUAGE_*.
static const char* BuiltInMessage(int index, int lang)
{
	struct Entry { int index; const char* text[MAX_LANGUAGE]; };

	static const Entry entries[] = {
		{ 113, { "'%s' defeated '%s' (%d/%d)", "'%s' derrot\xC3\xB3 a '%s' (%d/%d)", "'%s' derrotou '%s' (%d/%d)" } },
		// Duelos
		{ 114, { "'%s' beat '%s' in a duel with a bet", "'%s' le gan\xC3\xB3 a '%s' un duelo con apuesta", "'%s' venceu '%s' em um duelo com aposta" } },
		{ 115, { "'%s' beat '%s' in a duel and earned %d points", "'%s' le gan\xC3\xB3 un duelo a '%s' y sum\xC3\xB3 %d puntos", "'%s' venceu '%s' em um duelo e ganhou %d pontos" } },
		// Chaos Castle (0.98)
		{ 116, { "Chaos Castle will be closed after %d minute(s)", "Chaos Castle cerrar\xC3\xA1 en %d minuto(s)", "Chaos Castle fechar\xC3\xA1 em %d minuto(s)" } },
		{ 117, { "Chaos Castle is closed.", "Chaos Castle cerr\xC3\xB3.", "Chaos Castle fechou." } },
		{ 118, { "Chaos Castle %d will start in %d minute(s)", "Chaos Castle %d comenzar\xC3\xA1 en %d minuto(s)", "Chaos Castle %d come\xC3\xA7" "ar\xC3\xA1 em %d minuto(s)" } },
		{ 119, { "Chaos Castle has started!", "\xC2\xA1" "Chaos Castle comenz\xC3\xB3!", "Chaos Castle come\xC3\xA7ou!" } },
		{ 120, { "Chaos Castle has finished", "Chaos Castle finaliz\xC3\xB3", "Chaos Castle conclu\xC3\xAD" "do" } },
		{ 121, { "Not enough warriors to start the Chaos Castle!", "\xC2\xA1No hay suficientes guerreros para comenzar Chaos Castle!", "N\xC3\xA3o h\xC3\xA1 guerreiros suficientes para come\xC3\xA7" "ar o Chaos Castle!" } },
		{ 122, { "You're not strong enough to enter Chaos Castle", "No eres lo suficientemente fuerte para ingresar a Chaos Castle", "Voc\xC3\xAA n\xC3\xA3o \xC3\xA9 forte o suficiente para entrar no Chaos Castle" } },
		{ 123, { "You can not enter with transformation rings or mounted on pets!", "\xC2\xA1No puedes ingresar con anillos de transformaci\xC3\xB3n o montado en una mascota!", "Voc\xC3\xAA n\xC3\xA3o pode entrar com an\xC3\xA9is de transforma\xC3\xA7\xC3\xA3o ou montado em um pet!" } },
		{ 124, { "'%s' won %d zen", "'%s' gan\xC3\xB3 %d zen", "'%s' ganhou %d zen" } },
		{ 125, { "'%s' won the Chaos Castle", "'%s' gan\xC3\xB3 el Chaos Castle", "'%s' venceu o Chaos Castle" } },
		// Protección de la cuenta.  Del 200 en adelante: los números que siguen al
		// 115 ya los usa la 0.98.
		{ 200, { "There is a request to remove the protection of this account: it takes effect in %d hours.", "Hay un pedido para quitar la protecci\xC3\xB3" "n de esta cuenta: se cumple en %d horas.", "H\xC3\xA1" " um pedido para remover a prote\xC3\xA7" "\xC3\xA3" "o desta conta: ele se cumpre em %d horas." } },
		{ 201, { "(If it was not you, type /2fa to cancel it, and change your password.)", "(Si no fuiste vos, us\xC3\xA1" " el comando /2fa para cancelarlo, y cambi\xC3\xA1" " la contrase\xC3\xB1" "a.)", "(Se n\xC3\xA3" "o foi voc\xC3\xAA" ", use o comando /2fa para cancelar, e troque a senha.)" } },
		{ 202, { "Request cancelled: the account protection stays active. We recommend changing your password.", "Pedido cancelado: la protecci\xC3\xB3" "n de la cuenta sigue activa. Te recomendamos cambiar la contrase\xC3\xB1" "a.", "Pedido cancelado: a prote\xC3\xA7" "\xC3\xA3" "o da conta continua ativa. Recomendamos trocar a senha." } },
		{ 203, { "This account has no protection.", "Esta cuenta no tiene protecci\xC3\xB3" "n.", "Esta conta n\xC3\xA3" "o tem prote\xC3\xA7" "\xC3\xA3" "o." } },
		{ 204, { "The session is already unlocked.", "La sesi\xC3\xB3" "n ya est\xC3\xA1" " desbloqueada.", "A sess\xC3\xA3" "o j\xC3\xA1" " est\xC3\xA1" " desbloqueada." } },
		// Nombres de invasión que se muestran (messages.name de Invasions.toml).
		{ 205, { "Golden Invasion", "Invasi\xC3\xB3" "n de Dorados", "Invas\xC3\xA3" "o Dourada" } },
	};

	for (const Entry& entry : entries)
	{
		if (entry.index == index)
		{
			return entry.text[(lang >= 0 && lang < MAX_LANGUAGE) ? lang : 0];
		}
	}

	return nullptr;
}

char* CMessage::GetTextMessage(int index, int lang)
{
	if (lang >= 0 && lang < MAX_LANGUAGE)
	{
		std::map<int, MESSAGE_INFO>::iterator it = this->m_MessageInfo[lang].find(index);

		if (it != this->m_MessageInfo[lang].end())
		{
			return it->second.Message;
		}
	}

	if (const char* builtIn = BuiltInMessage(index, lang))
	{
		strcpy_s(this->m_DefaultMessage, builtIn);

		return this->m_DefaultMessage;
	}

	wsprintf(this->m_DefaultMessage, "Could not find message %d, lang %d!", index, lang);

	return this->m_DefaultMessage;
}
