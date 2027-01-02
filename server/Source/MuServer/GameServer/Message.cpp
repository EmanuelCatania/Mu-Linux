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
		{ 144, { "You received the Elf Soldier's blessing.", "Has recibido la bendici\xC3\xB3n del Soldado Elfo.", "Voc\xC3\xAA recebeu a b\xC3\xAAn\xC3\xA7\xC3\xA3o do Soldado \xC3\x89lfico." } },
		{ 145, { "The Elf Soldier only helps characters up to level %d.", "El Soldado Elfo solo ayuda a personajes hasta el nivel %d.", "O Soldado \xC3\x89lfico s\xC3\xB3 ajuda personagens at\xC3\xA9 o level %d." } },
		{ 146, { "Your Elf Soldier's blessing is still active.", "Tu bendici\xC3\xB3n del Soldado Elfo sigue activa.", "Sua b\xC3\xAAn\xC3\xA7\xC3\xA3o do Soldado \xC3\x89lfico ainda est\xC3\xA1 ativa." } },
		{ 147, { "The Elf Soldier is unavailable.", "El Soldado Elfo no est\xC3\xA1 disponible.", "O Soldado \xC3\x89lfico n\xC3\xA3o est\xC3\xA1 dispon\xC3\xADvel." } },
		{ 148, { "The Elf Soldier only helps characters up to %d resets.", "El Soldado Elfo solo ayuda a personajes hasta %d resets.", "O Soldado \xC3\x89lfico s\xC3\xB3 ajuda personagens at\xC3\xA9 %d resets." } },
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
		// Equipo que la clase ya no puede usar y baul temporal (0.99).
		{ 220, { "Your Dark Lord set was unequipped", "Se desequip\xC3\xB3 tu set del Dark Lord", "Seu set do Dark Lord foi desequipado" } },
		{ 221, { "With the 0.99 update, the Light Plate, Adamantine, Dark Steel and Dark Master sets", "Con la actualizaci\xC3\xB3n a la 0.99, los sets Light Plate, Adamantine, Dark Steel y Dark Master", "Com a atualiza\xC3\xA7\xC3\xA3o para a 0.99, os sets Light Plate, Adamantine, Dark Steel e Dark Master" } },
		{ 222, { "can only be worn by the Dark Lord.", "pasan a ser exclusivos del Dark Lord.", "passam a ser exclusivos do Dark Lord." } },
		{ 223, { "These pieces were unequipped from your character:", "Estas piezas se desequiparon de tu personaje:", "Estas pe\xC3\xA7" "as foram desequipadas do seu personagem:" } },
		{ 224, { "They are now in your inventory.", "Ya est\xC3\xA1n en tu inventario.", "Elas j\xC3\xA1 est\xC3\xA3o no seu invent\xC3\xA1rio." } },
		{ 225, { "Your inventory was full, so they are in your vault.", "Tu inventario estaba lleno, as\xC3\xAD que est\xC3\xA1n en tu ba\xC3\xBAl.", "Seu invent\xC3\xA1rio estava cheio, ent\xC3\xA3o elas est\xC3\xA3o no seu ba\xC3\xBA." } },
		{ 226, { "Your inventory was full, so they are in your vault number %d.", "Tu inventario estaba lleno, as\xC3\xAD que est\xC3\xA1n en tu ba\xC3\xBAl n\xC3\xBAmero %d.", "Seu invent\xC3\xA1rio estava cheio, ent\xC3\xA3o elas est\xC3\xA3o no seu ba\xC3\xBA n\xC3\xBAmero %d." } },
		{ 227, { "Your inventory and vaults were full, so they are in a temporary vault.", "Tu inventario y tus ba\xC3\xBAles estaban llenos, as\xC3\xAD que est\xC3\xA1n en un ba\xC3\xBAl temporal.", "Seu invent\xC3\xA1rio e seus ba\xC3\xBAs estavam cheios, ent\xC3\xA3o elas est\xC3\xA3o em um ba\xC3\xBA tempor\xC3\xA1rio." } },
		{ 228, { "Open it at the vault keeper. It expires in %d days: take your items out before then.", "Abrilo con el guardi\xC3\xA1n del ba\xC3\xBAl. Vence en %d d\xC3\xAD" "as: retir\xC3\xA1 tus \xC3\xADtems antes.", "Abra-o com o guardi\xC3\xA3o do ba\xC3\xBA. Ele vence em %d dias: retire seus itens antes disso." } },
		{ 229, { "Anything left inside when it expires is deleted.", "Lo que quede adentro al vencer se borra.", "O que restar dentro ao vencer \xC3\xA9 apagado." } },
		{ 230, { "You can still trade them, sell them or hand them to a Dark Lord.", "Pod\xC3\xA9s comerciarlas, venderlas o pas\xC3\xA1rselas a un Dark Lord.", "Voc\xC3\xAA ainda pode troc\xC3\xA1-las, vend\xC3\xAA-las ou entreg\xC3\xA1-las a um Dark Lord." } },
		{ 231, { "Your temporary vault expires in %d days.", "Tu ba\xC3\xBAl temporal vence en %d d\xC3\xAD" "as.", "Seu ba\xC3\xBA tempor\xC3\xA1rio vence em %d dias." } },
		{ 232, { "The temporary vault is only for taking items out.", "El ba\xC3\xBAl temporal es s\xC3\xB3lo para retirar.", "O ba\xC3\xBA tempor\xC3\xA1rio \xC3\xA9 s\xC3\xB3 para retirar." } },
		// Skills del Dark Lord (0.99): Summon y Critical Damage.
		{ 233, { "Summon cannot be used on this map.", "Summon no se puede usar en este mapa.", "Summon n\xC3\xA3o pode ser usado neste mapa." } },
		{ 234, { "A party member is already being summoned.", "Ya hay un miembro del party siendo invocado.", "J\xC3\xA1 h\xC3\xA1 um membro do grupo sendo invocado." } },
		{ 235, { "Close your windows before using Summon.", "Cerr\xC3\xA1 las ventanas antes de usar Summon.", "Feche as janelas antes de usar Summon." } },
		{ 236, { "You cannot be summoned to where your party leader is.", "No pod\xC3\xA9s ser invocado al lugar donde est\xC3\xA1 el Dark Lord de tu party.", "Voc\xC3\xAA n\xC3\xA3o pode ser invocado ao lugar onde est\xC3\xA1 o Dark Lord do seu grupo." } },
		{ 237, { "You will be summoned in %d seconds. Move to cancel.", "Vas a ser invocado en %d segundos. Movete para cancelar.", "Voc\xC3\xAA ser\xC3\xA1 invocado em %d segundos. Mova-se para cancelar." } },
		{ 238, { "The summon was cancelled.", "La invocaci\xC3\xB3n se cancel\xC3\xB3.", "A invoca\xC3\xA7\xC3\xA3o foi cancelada." } },
		{ 239, { "Critical damage increased by %d for %d seconds.", "Da\xC3\xB1o cr\xC3\xADtico aumentado en %d durante %d segundos.", "Dano cr\xC3\xADtico aumentado em %d durante %d segundos." } },
		{ 240, { "You need a party to use Summon.", "Necesit\xC3\xA1s un party para usar Summon.", "Voc\xC3\xAA precisa de um grupo para usar Summon." } },
		// Mascotas del Dark Lord (0.99).
		{ 241, { "The Dark Raven cannot learn more: your Command is too low to lead it.", "El Dark Raven no puede aprender m\xC3\xA1s: tu Liderazgo no alcanza para mandarlo.", "O Dark Raven n\xC3\xA3o pode aprender mais: seu Comando \xC3\xA9 baixo demais para lider\xC3\xA1-lo." } },
		{ 242, { "The Dark Horse cannot learn more: your level is too low to ride it.", "El Dark Horse no puede aprender m\xC3\xA1s: tu nivel no alcanza para montarlo.", "O Dark Horse n\xC3\xA3o pode aprender mais: seu n\xC3\xADvel \xC3\xA9 baixo demais para mont\xC3\xA1-lo." } },
		// Kalima (0.99).
		{ 243, { "A Kalima gate cannot be opened here.", "Ac\xC3\xA1 no se puede abrir un portal a Kalima.", "N\xC3\xA3o \xC3\xA9 poss\xC3\xADvel abrir um portal para Kalima aqui." } },
		{ 244, { "You already have a Kalima gate open.", "Ya ten\xC3\xA9s un portal a Kalima abierto.", "Voc\xC3\xAA j\xC3\xA1 tem um portal para Kalima aberto." } },
		{ 245, { "You need level %d to enter Kalima %d.", "Necesit\xC3\xA1s nivel %d para entrar a Kalima %d.", "Voc\xC3\xAA precisa do n\xC3\xADvel %d para entrar em Kalima %d." } },
		{ 246, { "Only up to level %d can enter Kalima %d.", "S\xC3\xB3lo hasta el nivel %d se entra a Kalima %d.", "S\xC3\xB3 at\xC3\xA9 o n\xC3\xADvel %d se entra em Kalima %d." } },
		{ 247, { "This gate belongs to %s's party.", "Este portal es del party de %s.", "Este portal \xC3\xA9 do grupo de %s." } },
		{ 248, { "The gate is full.", "El portal ya no tiene lugar.", "O portal n\xC3\xA3o tem mais lugar." } },
		{ 249, { "Gate to Kalima %d open for %d seconds.", "Portal a Kalima %d abierto por %d segundos.", "Portal para Kalima %d aberto por %d segundos." } },
		{ 250, { "Your gate to Kalima %d closed.", "Tu portal a Kalima %d se cerr\xC3\xB3.", "Seu portal para Kalima %d fechou." } },
		{ 251, { "A gate to Kalima %d opened for %d seconds.", "Se abri\xC3\xB3 un portal a Kalima %d por %d segundos.", "Abriu-se um portal para Kalima %d por %d segundos." } },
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
