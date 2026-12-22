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
		// Devil Square, Chaos Goblin y anillos de inicio (0.98, Webzen 0.98.10).
		{ 126, { "You cannot enter more than %d times a day.", "No pod\xC3\xA9" "s entrar m\xC3\xA1" "s de %d veces por d\xC3\xAD" "a.", "Voc\xC3\xAA" " n\xC3\xA3" "o pode entrar mais de %d vezes por dia." } },
		{ 127, { "Only characters of level %d or higher can mix at the Chaos Goblin.", "S\xC3\xB3" "lo los personajes de nivel %d o m\xC3\xA1" "s pueden hacer mezclas en el Chaos Goblin.", "S\xC3\xB3" " personagens de n\xC3\xAD" "vel %d ou mais podem fazer combina\xC3\xA7" "\xC3\xB5" "es no Chaos Goblin." } },
		{ 128, { "You can drop this ring from level %d.", "Este anillo se puede soltar desde el nivel %d.", "Este anel pode ser solto a partir do n\xC3\xAD" "vel %d." } },
		{ 129, { "Happy Friendship Day!", "\xC2\xA1" "Feliz d\xC3\xAD" "a del amigo!", "Feliz dia do amigo!" } },
		// Protección de la cuenta.  Del 200 en adelante: los números que siguen al
		// 115 ya los usa la 0.98.
		{ 200, { "There is a request to remove the protection of this account: it takes effect in %d hours.", "Hay un pedido para quitar la protecci\xC3\xB3" "n de esta cuenta: se cumple en %d horas.", "H\xC3\xA1" " um pedido para remover a prote\xC3\xA7" "\xC3\xA3" "o desta conta: ele se cumpre em %d horas." } },
		{ 201, { "(If it was not you, type /2fa to cancel it, and change your password.)", "(Si no fuiste vos, us\xC3\xA1" " el comando /2fa para cancelarlo, y cambi\xC3\xA1" " la contrase\xC3\xB1" "a.)", "(Se n\xC3\xA3" "o foi voc\xC3\xAA" ", use o comando /2fa para cancelar, e troque a senha.)" } },
		{ 202, { "Request cancelled: the account protection stays active. We recommend changing your password.", "Pedido cancelado: la protecci\xC3\xB3" "n de la cuenta sigue activa. Te recomendamos cambiar la contrase\xC3\xB1" "a.", "Pedido cancelado: a prote\xC3\xA7" "\xC3\xA3" "o da conta continua ativa. Recomendamos trocar a senha." } },
		{ 203, { "This account has no protection.", "Esta cuenta no tiene protecci\xC3\xB3" "n.", "Esta conta n\xC3\xA3" "o tem prote\xC3\xA7" "\xC3\xA3" "o." } },
		{ 204, { "The session is already unlocked.", "La sesi\xC3\xB3" "n ya est\xC3\xA1" " desbloqueada.", "A sess\xC3\xA3" "o j\xC3\xA1" " est\xC3\xA1" " desbloqueada." } },
		// Nombres de invasión que se muestran (messages.name de Invasions.toml).
		{ 205, { "Golden Invasion", "Invasi\xC3\xB3" "n de Dorados", "Invas\xC3\xA3" "o Dourada" } },
		// Laberinto del Minotauro (0.97.57).
		{ 206, { "[Minotaur Labyrinth] Opens in %d minute(s): talk to Daedalus in Lorencia.", "[Laberinto del Minotauro] Abre en %d minuto(s): habl\xC3\xA1" " con D\xC3\xA9" "dalo en Lorencia.", "[Labirinto do Minotauro] Abre em %d minuto(s): fale com D\xC3\xA9" "dalo em Lorencia." } },
		{ 207, { "[Minotaur Labyrinth] It has begun! %d minutes to reach Theseus at the end of Exile.", "[Laberinto del Minotauro] \xC2\xA1" "Empez\xC3\xB3" "! %d minutos para llegar hasta Teseo, al final del Exilio.", "[Labirinto do Minotauro] Come\xC3\xA7" "ou! %d minutos para chegar at\xC3\xA9" " Teseu, no fim do Ex\xC3\xAD" "lio." } },
		{ 208, { "[Minotaur Labyrinth] It is over: the labyrinth is closed.", "[Laberinto del Minotauro] Termin\xC3\xB3" ": el laberinto se cerr\xC3\xB3" ".", "[Labirinto do Minotauro] Terminou: o labirinto foi fechado." } },
		{ 209, { "[Minotaur Labyrinth] %s escaped the labyrinth and rescued Theseus.", "[Laberinto del Minotauro] %s escap\xC3\xB3" " del laberinto y rescat\xC3\xB3" " a Teseo.", "[Labirinto do Minotauro] %s escapou do labirinto e resgatou Teseu." } },
		{ 210, { "The labyrinth is closed. It opens in %d minute(s).", "El laberinto est\xC3\xA1" " cerrado. Abre en %d minuto(s).", "O labirinto est\xC3\xA1" " fechado. Abre em %d minuto(s)." } },
		{ 211, { "Daedalus: an exiled traveler begs to be rescued. Find Theseus at the end of Exile, and do not let the Minotaur catch you.", "D\xC3\xA9" "dalo: un viajero exiliado pide que lo rescaten. Busc\xC3\xA1" " a Teseo al final del Exilio, y no dejes que el Minotauro te alcance.", "D\xC3\xA9" "dalo: um viajante exilado pede resgate. Encontre Teseu no fim do Ex\xC3\xAD" "lio, e n\xC3\xA3" "o deixe o Minotauro alcan\xC3\xA7" "ar voc\xC3\xAA" "." } },
		{ 212, { "May the gods guide you. Run!", "Que los dioses te gu\xC3\xAD" "en. \xC2\xA1" "Corr\xC3\xA9" "!", "Que os deuses guiem voc\xC3\xAA" ". Corra!" } },
		{ 213, { "The labyrinth is quiet... for now.", "El laberinto est\xC3\xA1" " tranquilo... por ahora.", "O labirinto est\xC3\xA1" " tranquilo... por enquanto." } },
		{ 214, { "You made it! Your reward is in your inventory.", "\xC2\xA1" "Lo lograste! El premio est\xC3\xA1" " en tu inventario.", "Voc\xC3\xAA" " conseguiu! O pr\xC3\xAA" "mio est\xC3\xA1" " no seu invent\xC3\xA1" "rio." } },
		{ 215, { "Inventory full: your reward is in your vault.", "Inventario lleno: el premio qued\xC3\xB3" " en tu ba\xC3\xBA" "l.", "Invent\xC3\xA1" "rio cheio: o pr\xC3\xAA" "mio ficou no seu ba\xC3\xBA" "." } },
		{ 216, { "There is no room in your inventory or your vault. Free some space and talk to Theseus again before the event ends.", "No hay lugar ni en tu inventario ni en tu ba\xC3\xBA" "l. Liber\xC3\xA1" " espacio y volv\xC3\xA9" " a hablar con Teseo antes de que termine el evento.", "N\xC3\xA3" "o h\xC3\xA1" " espa\xC3\xA7" "o no seu invent\xC3\xA1" "rio nem no seu ba\xC3\xBA" ". Libere espa\xC3\xA7" "o e fale com Teseu de novo antes que o evento termine." } },
		{ 217, { "You already have your reward, traveler.", "Ya te di tu recompensa, viajero.", "Voc\xC3\xAA" " j\xC3\xA1" " recebeu sua recompensa, viajante." } },
		{ 218, { "You cannot use /move inside the labyrinth.", "No pod\xC3\xA9" "s usar /move dentro del laberinto.", "Voc\xC3\xAA" " n\xC3\xA3" "o pode usar /move dentro do labirinto." } },
		{ 219, { "You need level %d to enter the labyrinth.", "Necesit\xC3\xA1" "s nivel %d para entrar al laberinto.", "Voc\xC3\xAA" " precisa do n\xC3\xAD" "vel %d para entrar no labirinto." } },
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
