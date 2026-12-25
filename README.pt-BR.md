# Mu Linux 97K

[![Site](https://img.shields.io/badge/site-mu--linux.com-0ea5e9?logo=googlechrome&logoColor=white)](https://mu-linux.com/pt-br/) [![XERJ Corpus Hub contributor](https://hub.xerj.org/contributors/EmanuelCatania/badge.svg)](https://hub.xerj.org/contributors/EmanuelCatania)

[![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k?label=server&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-web?label=web&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-web) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mu-editor?label=editor&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mu-editor) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mysql?label=mysql&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mysql) 

[🇦🇷 Español](README.md) | [🇺🇸 English](README.en.md) | 🇧🇷 Português

Servidor e cliente do Mu Online 0.97k num único repositório. O servidor (Mu-Linux, baseado no MuEmu 0.97k) roda nativamente no Linux, com Docker, painel web e editor opcional; o cliente é reconstruído a partir do binário original e roda no Windows e no Linux.

| Pasta | O que contém |
|---|---|
| `server/` | Servidor: fontes (`Source/`), dados (`server/MuServer/`), CMake e Docker |
| `client/` | Cliente: veja o [README](client/README.pt-BR.md) |
| `web/`, `editor/` | Painel web e editor de dados |
| `pterodactyl/`, `Pterodactyl eggs/` | Runtime e eggs do Pterodactyl |
| `docs/` | Guias de migração |

Cliente e servidor compartilham a numeração e saem juntos em cada Release. Até a 0.97.40 o cliente ficava em [Mu-97k-Client-Source](https://github.com/EmanuelCatania/Mu-97k-Client-Source), onde continuam os Releases anteriores.

## Novidades da 0.99 (em desenvolvimento)

A linha 0.99 soma o que a Webzen adicionou entre a 0.99.00 e a 0.99.60: o Dark
Lord e tudo o que chegou com ele. É compilada com `MU_VERSION_099`; as linhas
0.97 e 0.98 continuam disponíveis com `MU_VERSION_097` e `MU_VERSION_098`.

- **Dark Lord:** a quinta classe, com Liderança como quinto atributo, seus
  cetros, seus sets e a Capa do Lord. Pode ser criado quando a conta tem um
  personagem do nível definido em `DLCreateLevel_AL*` (220).
- **Skills do Dark Lord:** Force, Fire Burst, Earthshake, Summon, Critical
  Damage, Electric Spike e Force Wave.
- **Dark Horse e Dark Raven:** o cavalo é montaria e o corvo ataca sozinho; os
  dois sobem de nível, e o treinador de mascotes os cura e os revive.
- **Kalima:** seis níveis. Cinco Símbolos de Kundun do mesmo nível fazem o
  Mapa Perdido, que abre o portal ao ser jogado no chão. No nível 6 está
  Kundun.
- **Sets ancient:** itens com nome de set e bônus por quantidade de peças, com
  sua janela. Caem de Kundun.
- **Itens +12 e +13,** com suas misturas do Chaos.
- **Guild:** janela nova de três abas, cargos (sub-mestre e mestres de
  batalha), **alianças** entre guilds e **guild hostil**. Comandos `/alianca`,
  `/hostil` e `/fimhostil`; chat de aliança com `@@`.
- **Tela de seleção de personagem** da 0.99.15.
- **Coração do Dark Lord** (cai em Lorencia, Devias e Noria para personagens
  de nível baixo) e **bolo da lua** (desligado por padrão).
- Não é possível apagar um personagem que está em um guild
  (`CharacterDeleteGuildBlock`).
- A classe de monstro passa a 16 bits: os índices não terminam mais em 255.
- **Web:** tema *Daedalus · Dark Lord* (o fundo original do template, com o
  Dark Lord a cavalo) e o Dark Lord nos rankings.

**Compatibilidade:** cliente e server precisam ser os dois 0.99.

### Como atualizar a partir da 0.98 ou da 0.97

Dá para atualizar um server 0.98 ou 0.97.57 mantendo contas e personagens.

1. **Backup** do banco e dos volumes.
2. **Imagens:** a tag `0.99` (`docker-compose.images.yml` já traz).
3. **Banco de dados:** nada a fazer à mão. Ao iniciar, o DataServer cria as
   tabelas e colunas novas (Liderança, mascotes, baú temporário, alianças).
4. **Dados:** também não há arquivos para copiar. Ao iniciar, `mu-data upgrade`
   traz para os seus volumes os arquivos, linhas e chaves novas sem sobrescrever
   o que você editou, e descobre sozinho se o volume vem da 0.97 ou da 0.98. O
   resumo sai no log do contêiner e o detalhe fica em
   `Data/.mu-data/upgrade.log`. Veja [docs/actualizar-datos.md](docs/actualizar-datos.md).
5. **Índices ocupados:** se você tinha adicionado monstros, itens ou skills
   próprios em um índice que esta versão usa para outra coisa (Kalima ocupa os
   monstros 144–149, 160, 161, 174–179, 183–197 e 260–275), o log avisa a cada
   início, com o nome da sua linha e o da versão. A sua linha não é alterada,
   mas os spawns e bolsas novas que usam esse índice vão usá-la: mova a sua
   para um índice livre (de 900 em diante nenhuma versão usa) junto com os
   spawns e bolsas que a usam, e copie no índice ocupado a linha da versão
   (está em `/opt/mu/Factory/Data/`).
6. **A partir de uma 0.97 anterior à 0.97.57:** faça primeiro os passos do guia
   dela (abaixo); os dados em TOML de `Data/Maps` e `Data/Items` precisam
   existir antes deste passo.
7. **Cliente:** distribua o cliente 0.99 pelo launcher ou manualmente.

## Novidades da 0.98 (em desenvolvimento)

A linha 0.98 reproduz o que a Webzen adicionou entre a 0.97.12 e a 0.99.00,
antes do Dark Lord ("0.97+99"). É compilada com `MU_VERSION_098`; a linha 0.97
continua disponível com `MU_VERSION_097`.

- **Skills do Dark Wizard:** Decay, Ice Storm e Nova (carregada segurando o
  botão), com seus pergaminhos.
- **Quests do Marlon:** *Gain Hero Status* (DW, DK e FE com segunda classe,
  nível 220) e *Secret of the Dark Stone* (Blade Knight), que libera o
  **combo** do Dark Knight. O Marlon muda de mapa a cada 20 minutos.
- **Sets da 0.99:** Dark Soul, Hurricane e Red Spirit, com a Dark Reign Blade,
  o Arrow Viper Bow e o Staff of Kundun. Também a Great Reign Crossbow e o
  Triple Shot de quatro flechas com as bestas grandes.
- **Sets do Dark Lord para DW e DK:** Light Plate, Adamantine, Dark Steel e
  Dark Master podem ser usados pelo mago e pelo cavaleiro. Dark Master pede a
  segunda classe e não cai de monstros.
- **Evento do White Wizard:** invasão a cada 4 horas em Lorencia, Devias ou
  Noria com ogros destrutivos; o mago deixa cair o Wizard's Ring.
- **Amigos e correio (tecla F ou o botão da barra):** as janelas da 0.99 da
  Webzen, com a lista de amigos e o status, pedidos de amizade e cartas entre
  personagens com a foto animada de quem escreveu (24 poses). Cada carta custa
  1000 zen e é apagada após 30 dias (`[Friend] MailDays` no `DataServer.ini`).
  Não há salas de chat: o botão Chat abre um sussurro.
- Tooltip de skill com o dano para DK, elfa e MG, e som ao subir de nível.
- Tabela de skills de 256 e atlas de ícones maior.
- Imagens do Docker Hub com nome novo: `mu-linux-server`, `-db`, `-web`,
  `-editor` e `-pterodactyl`, com a tag de linha `0.98`. O painel web avisa se
  a versão do server não é a dele.

**Compatibilidade:** cliente e server precisam ser os dois 0.98; um cliente
0.97 não entra num server 0.98, nem o contrário.

### Como atualizar a partir da 0.97

Dá para atualizar um server 0.97, mantendo contas e personagens, ou começar do
zero com volumes novos. Para atualizar:

1. **Backup** do banco.
2. **Imagens:** os nomes novos com a tag `0.98` (`docker-compose.images.yml`
   já os usa).
3. **Banco de dados:** sem passos manuais. Ao iniciar, o DataServer cria
   `MuServerInfo`, `Friend`, `FriendRequest` e `FriendMail`. Elfas com as
   invocações do orbe +7 a +10 são migradas ao carregar (essas skills passam
   de 37–40 a 160–163).
4. **Volumes:** `Data/` é um volume, então os arquivos novos não chegam
   sozinhos. Copie desta versão:
   - `Data/Skill/Skill.txt`;
   - `Data/Item/Item.txt`, `ItemOption.txt` e `ItemMove.txt`, e em
     `Data/Items/` os arquivos `00-swords`, `04-bows`, `05-staffs`, `07` a `11`
     e `13-helpers`;
   - `Data/Monster/Monster.txt` e `Data/Monster/MonsterMove.txt`;
   - `Data/Quest/` (`Quest.txt`, `QuestObjective.txt` e `QuestReward.txt`);
   - `Data/Events/Invasions/Invasions.toml` e `Spawns.toml`;
   - `Data/EventItemBagManager.txt` e `Data/EventItemBag/037 - White Wizard.txt`;
   - `Data/Text/*/Client.txt`.

   O `GameServerInfo - StartUp.dat` é corrigido ao iniciar (0.98.00) e o
   `DataServer.ini` funciona sem a seção `[Friend]` (30 dias).
5. **Cliente:** distribua o cliente 0.98 pelo launcher ou manualmente.
## Novidades da 0.97.57

- **Evento Minotaur Exile:** Exile vira um labirinto por 30 minutos, às 10:00 e às 22:00 (hora do server). Entra-se falando com Dédalo em Lorencia e é preciso chegar até Teseu, no fim do mapa. Enquanto dura, `/move` e o teleport do mago não funcionam em Exile.
  - **Monstros:** 5 Astérios que matam com um golpe, 20 Minotauros que tiram metade da vida máxima por golpe (uma poção entre golpes reinicia a contagem) e 100 Minotauros de osso que congelam e deixam lento. Nenhum pode ser morto; todos patrulham e perseguem quem veem.
  - **Prêmio:** +5 níveis, um Kundun +3, 5 Bless, 5 Soul e 1 Life.
  - Configura-se em `Data/Events/Minotaur/Minotaur.toml` (horários, duração, nível mínimo, monstros, prêmio). `/minotaurstart` inicia o evento manualmente.
- **`compile.sh` para montar os clientes do seu server:** pergunta o IP ou domínio, a chave do server, quais clientes (Windows, Linux, web) e qual launcher, confere se as ferramentas estão instaladas e deixa os executáveis separados por sistema. Na VPS também os registra no MU-Guard e os publica como patch. Ver [docs/compilar-clientes.md](docs/compilar-clientes.md) (em espanhol).
- **Teleport do mago:** não fica mais travado se o server não responde ao pedido.
- **Monstros adicionados:** podem usar os sons de outro modelo e ter velocidade própria ao andar (`sounds` e `speed` em `Content/monster/spawn.toml`), e não se levantam mais depois de morrer. Um monstro que se teletransporta aparece com fade e brilho.
- **Texturas adicionadas:** com muitos itens ou sets adicionados, as cabeças de dragão da barra em tela larga não são mais desenhadas com a textura de outro item.
- **Desempenho:** menos trabalho por quadro em mapas com muitos objetos (em Noria, a captura da cena leva metade do tempo) e partículas agrupadas por textura. Nota-se mais no cliente web no celular.

**Compatibilidade:** o protocolo continua na versão 16. O cliente 0.97.56 entra num server 0.97.57, mas para ver o evento é preciso o cliente 0.97.57 (traz os modelos dos minotauros).

### Como atualizar a partir da 0.97.56

1. **Imagens:** `pull`, ou as imagens com tag `0.97.57`, e `docker compose up -d`.
2. **Volumes:** `Data/` é um volume, então os arquivos novos não chegam sozinhos. Copie desta versão:
   - `Data/Events/Minotaur/` (o evento);
   - `Data/Maps/05-Exile/Spawns.toml` e `Gates.toml`, e `Data/Maps/00-Lorencia/Spawns.toml` (Dédalo);
   - `Data/Monster/Monster.txt` e `Data/Text/*/Monster.txt` (os monstros e NPCs novos);
   - `Data/Custom/Encoder/CustomMonster.txt` (os modelos dos minotauros);
   - `Data/Command.txt` (`/minotaurstart`);
   - `Data/Message_*.txt`, opcional: as mensagens do evento já vêm embutidas no server.

   Se você alterou algum desses arquivos, passe as diferenças à mão em vez de sobrescrevê-lo.
3. **Cliente:** distribua o cliente 0.97.57 pelo launcher ou à mão. Com MU-Guard, registre antes o executável novo e refaça `Data/Guard/Files.txt`.

**Pterodactyl:** selecione `0.97.57` em `MU_RELEASE_TAG` e copie os mesmos arquivos de `Data/`.

Se você vem de uma versão anterior, siga também os passos da 0.97.56.

## Novidades da 0.97.56

- **Web:** na 0.97.55, abrir "Minha conta" encerrava o painel web e o site respondia 502. Corrigido.
- Um erro em uma página do painel não encerra mais o site: essa página responde 500 e o detalhe fica no log.
- **Título e informações do servidor** (*Configurações* do painel de admin): o nome do site, que aparece na aba, no menu e no rodapé, e uma faixa deslizante na página inicial com até 12 dados (versão, experiência, drop, nível máximo...), cada um com um detalhe opcional.
- A web mostra o mapa 6 como Stadium e o 17 como Duel Arena.

**Compatibilidade:** o protocolo continua na versão 16. Cliente e server 0.97.56 são compatíveis com os 0.97.55.

### Como atualizar a partir da 0.97.55

1. **Imagens:** `pull`, ou as imagens com tag `0.97.56`, e `docker compose up -d`. Não há dados, tabelas nem arquivos de compose novos. Basta atualizar a web.
2. **Cliente:** não é preciso atualizar.

Se você vem de uma versão anterior, siga também os passos da 0.97.55.

## Novidades da 0.97.55

- **Senha secundária (opcional):** cada conta pode escolher entre nenhuma, uma senha própria ou um app autenticador (2FA com QR). É pedida uma vez por sessão, antes de apagar um personagem, usar o baú, negociar, vender, soltar itens ou sair do guild.
- **Conta na tela de login:** criar a conta, recuperar a senha e trocá-la sem sair do cliente. Outro botão volta para a lista de servers.
- **Duelos:** `/duel` desafia o jogador apontado ou nomeado (nível 10 ou mais). São três modos: aposta de itens ou zen, pontos para o ranking e prática. A luta acontece em uma arena própria, até 15 pontos.
- **Pergaminhos de portal por mapa:** são o Town Portal Scroll de +1 a +9 e levam a Lorencia, Noria, Devias, Dungeon, Lost Tower, Atlans, Tarkan, Stadium e Icarus.
  - Não pedem o nível do mapa, mas mantêm os outros requisitos: Atlans sem Uniria nem Dinorant, Icarus com asas ou Dinorant.
  - Caem no Devil Square. Os dos mapas altos, só com os monstros de maior nível e com menor chance.
  - Destino, nome e tooltip são configurados por nível em `Data/Items/14-potions.toml`.
- **Painel web:**
  - 2FA, códigos de backup e recuperação da conta;
  - desbloqueio do baú e redistribuição de pontos;
  - ranking de duelos;
  - o email pode ser confirmado com um código, se o SMTP estiver configurado.
- **Telefone perdido:** remover a proteção com um código de backup pede também um código por email. Sem SMTP, espera 72 horas. O jogo avisa ao entrar se há um pedido pendente, e `/2fa` o cancela.
- **Idioma:** trocá-lo com o jogo aberto atualiza também os textos enviados pelo server.
- **Invasões:** o nome mostrado nos avisos pode ser traduzido.
- Correções:
  - as armas com brilho nas costas ficavam cobertas pelo corpo;
  - os avisos do centro da tela eram cortados no meio de uma palavra;
  - os itens dos painéis eram desenhados por cima da janela de skins;
  - dependências do painel web com falhas de segurança conhecidas (`nodemailer`, `geoip-lite`).

**Compatibilidade:** o protocolo passa para a versão 16. **Cliente e server são atualizados juntos:** um cliente 0.97.54 não entra em um server 0.97.55, nem o contrário.

### Como atualizar a partir da 0.97.54

O banco de dados não exige passos: as tabelas novas (`MEMB_SECURITY`, `MEMB_SECURITY_REMOVAL` e `RankingDuel`) são criadas ao iniciar.

1. **Imagens:** `pull`, ou as imagens com tag `0.97.55`.
2. **Volumes:** `Data/` é um volume, então os arquivos novos não chegam sozinhos. Copie desta versão:
   - `Data/Terrain/Terrain18.att` e `Data/Maps/17-DuelArena/` (arena de duelos);
   - `Data/Items/14-potions.toml` e `Data/Maps/09-DevilSquare1/Drops.toml` (portais e seu drop);
   - `Data/Text/*/Client.txt` e `Data/Message_*.txt` (textos);
   - `Data/Events/Invasions/Invasions.toml`, opcional: o nome traduzido da invasão Golden.

   Se você mudou algum desses arquivos, passe as diferenças manualmente em vez de sobrescrevê-lo.
3. **`.env` (opcional):** `SMTP_*` para os códigos por email e `PROTECTION_REMOVAL_HOURS` para a espera. É necessário o `docker-compose.yml` novo.
4. **JoinServer (opcional):** a seção `[AccountSecurity]` do `JoinServer.ini` ajusta as contas criadas pelo cliente: `ClientRegister` (`0` desliga), `MaxAccountsPerIp` (3) e `RegisterWindowHours` (24).
5. **Cliente:** distribua o cliente 0.97.55 pelo launcher ou manualmente, junto com o server. Com MU-Guard, registre antes o executável novo e refaça `Data/Guard/Files.txt`.

**Pterodactyl:** selecione `0.97.55` em `MU_RELEASE_TAG`, substitua os binários como na 0.97.54 e copie os mesmos arquivos de `Data/`.

## Novidades da 0.97.54

- **Barra de experiência:** usa a curva de experiência do server. Volta a 0 ao
  subir de nível em vez de ficar travada em 9.
- **Limite de nível alto:** com `MaxCharacterLevel` em 1000 não aparecem mais
  quadrados brancos nas esferas de vida e mana, na barra de AG e nos botões,
  nem no cliente desktop nem no web. A experiência é mostrada sem sinal depois
  do nível ~800.
- **Mapa (Tab):** clique duplo numa área caminhável e o personagem anda
  sozinho até lá. Um clique no mundo, uma skill ou trocar de mapa cancelam.
- **Blood Castle:** o server no Linux monta corretamente o pacote com o
  resultado do evento.

**Compatibilidade:** o protocolo continua na versão 15. Cliente e server
0.97.54 são compatíveis com os 0.97.53.

### Como atualizar a partir da 0.97.53

1. **Imagens:** `pull`, ou as imagens com tag `0.97.54`, e
   `docker compose up -d`. Não há dados, tabelas nem arquivos de compose novos.
2. **Cliente:** distribua o cliente 0.97.54 pelo launcher ou manualmente.

**Pterodactyl:** selecione `0.97.54` em `MU_RELEASE_TAG` e substitua os
binários como na 0.97.53.

## Novidades da 0.97.53

- **Sem `item.bmd` nem `skill.bmd`:** o cliente pega os nomes e dados de itens
  e skills só do catálogo que o server envia (`Item.txt` e `Skill.txt`). O que
  se muda no server aparece no cliente sem mexer em arquivos do cliente. Corrige
  os tooltips vazios de itens adicionados e o dano de skills que não batia com o
  do server.
- **Editor web:** os editores de shops e de inventário listam todos os itens do
  `Item.txt` do server, incluindo os adicionados. Os que não têm imagem aparecem
  com um "(?)" do tamanho real do item.
- **Cliente web:** deixar a aba em segundo plano não desconecta mais nem acelera
  o jogo ao voltar.
- Correções: um fechamento do cliente ao carregar skins enquanto chegavam
  pacotes do server.

**Compatibilidade:** o protocolo continua na versão 15, mas **o cliente 0.97.53
precisa de um server 0.97.53**: os nomes das skills e os nomes longos dos itens
vanilla agora chegam no catálogo. Um server 0.97.53 aceita clientes 0.97.52.

### Como atualizar a partir da 0.97.52

1. **Imagens:** `pull`, ou as imagens com tag `0.97.53`, e
   `docker compose up -d`. Não há dados, tabelas nem arquivos de compose novos.
   Atualize o server **antes** dos clientes.
2. **Cliente:** distribua o cliente 0.97.53 pelo launcher ou à mão. Se sobrarem
   `item.bmd` ou `skill.bmd` em `Content/`, eles não são mais usados.

**Pterodactyl:** selecione `0.97.53` em `MU_RELEASE_TAG` e substitua os
binários como na 0.97.52.

## Novidades da 0.97.52

- **Logs do servidor ao vivo** no painel web (*Editor do servidor > Logs do
  servidor*): GameServer, ConnectServer, JoinServer e DataServer, com filtro e
  acompanhamento. Inclui um console para pedir recargas (`common`, `shop`,
  `all`...) sem entrar no contêiner.
- **Resoluções do monitor:** o cliente desktop e o launcher só oferecem as
  resoluções que o monitor tem. Se a salva não existir, ao iniciar é usada a
  maior que cabe. Evita a tela cortada e o mouse que não chega à borda de baixo.
- **Guia de problemas frequentes** ([docs/problemas-frecuentes.md](docs/problemas-frecuentes.md),
  em espanhol, e no [site](https://mu-linux.com/pt-br/docs/problemas-frequentes/)),
  mais um guia do [Docker Desktop no Windows](https://mu-linux.com/pt-br/docs/docker-desktop/).
  O servidor avisa ao iniciar se `PUBLIC_IP` estiver vazio.
- Correções: salvar o **CFG geral** pelo painel não o recarregava.

**Compatibilidade:** o protocolo continua na versão 15. Clientes e servidores
0.97.51 e 0.97.52 se misturam sem problemas.

### Como atualizar a partir da 0.97.51

1. **Arquivos de compose:** pegue os desta versão (`docker-compose.images.yml`
   ou `docker-compose.editor.yml`): o editor agora monta o volume de logs.
2. **Imagens:** `pull`, ou as imagens com tag `0.97.52`, e
   `docker compose up -d`. Não há dados nem tabelas novas.
3. **Cliente:** distribua o cliente 0.97.52 pelo launcher ou à mão.

**Pterodactyl:** selecione `0.97.52` em `MU_RELEASE_TAG` e substitua os
binários como na 0.97.51.

## Novidades da 0.97.51

- **Skins.** Mudam a aparência do personagem, não seus atributos. São escolhidas
  na janela K (tecla K), com abas de sets, asas, pets e armas e prévia giratória.
  - Completar um set do jogo o desbloqueia para a conta; armas e escudos são
    desbloqueados ao equipá-los.
  - As skins de `Content/skin` são desbloqueadas com um código (`/skin <código>`
    ou pela janela). Vêm as asas Rainbow Spirit, as seis armas Blue Eye e o pet
    Butterfree (códigos `arcoiris`, `blueeye` e `butterfree`).
  - São configuradas em `Data/Skins/Skins.toml`, também pelo painel web
    (*Editor do servidor > Skins e códigos*).
- **Celestial Warden**, novo NPC de misturas em Noria (185, 105).
  - Adiciona um skill a uma arma ou escudo que não tenha.
  - Tinge o brilho dos +7 ou mais com **Glow Crystals**: 24 cores, misturas
    entre cristais e uma receita para remover a cor. O cristal base sai das
    bolsas do Blood Castle.
  - Os NPCs de misturas são definidos em `Data/ChaosMix/Npcs.toml` e cada
    receita de `Recipes.toml` diz qual NPC a oferece. O chaos box tem um botão
    **Receitas** com o guia de combinações.
- **Baús do `/ware` pelo painel:** com mais de um baú, o título mostra o número e
  duas setas passam para o anterior ou o seguinte.
- **Bônus de set completo** visível no painel C, com um extra opcional para sets
  excellent (`ArmorSetExcellent*` em `GameServerInfo - Common.dat`; em 0 fica
  como no 0.97k).
- `MU_VERSION` identifica a versão da Webzen que é compilada (veja o
  [README do cliente](client/README.pt-BR.md)).
- Correções:
  - os NPCs congelavam ao voltar ao viewport (ferreiro, chaos goblin);
  - na versão web os emoji apareciam como quadradinhos;
  - a captura de tela da versão web deixava o quadro sem desenhar;
  - `docker-compose.images.yml` não tinha a versão web.

**Compatibilidade:** o protocolo continua na versão 15, então um cliente 0.97.50
entra em um server 0.97.51. As funções novas usam pacotes novos: para tê-las é
preciso cliente e server 0.97.51.

### Como atualizar a partir da 0.97.50

O banco de dados não exige passos: as tabelas de skins (`AccountSkin`,
`AccountSkinCode` e `CharacterSkin`) são criadas ao iniciar.

1. **Imagens:** `pull`, ou as imagens com tag `0.97.51`.
2. **Volumes:** `Data/` é um volume, então os arquivos novos não chegam
   sozinhos. Copie desta versão:
   - `Data/ChaosMix/Npcs.toml` e `Data/ChaosMix/Recipes.toml`;
   - `Data/Skins/Skins.toml`;
   - `Data/Item/Item.txt`, `Data/Monster/Monster.txt` e
     `Data/Custom/Encoder/CustomMonster.txt`;
   - `Data/Maps/03-Noria/Spawns.toml`;
   - `Data/EventItemBag/017` a `022` (Blood Castle);
   - `Data/Text/*/` (`Client.txt`, `Item.txt`, `Monster.txt`).

   As chaves novas de `GameServerInfo - Common.dat` (`ArmorSetExcellent*`)
   valem 0 se faltarem.
3. **Cliente:** distribua o cliente 0.97.51 pelo launcher ou manualmente.

**Pterodactyl:** selecione `0.97.51` em `MU_RELEASE_TAG` e substitua os binários
como na 0.97.50.

## Novidades da 0.97.50 — conclusão da Fase 5

A 0.97.50 conclui a Fase 5: conteúdo compartilhado entre cliente e servidor,
autoridade do servidor e segurança.

- **Launcher e atualizador.** O cliente é instalado e atualizado pelo launcher
  (Windows e Linux, AppImage). A base, a música e o pacote HD vêm assinados
  das Releases do projeto. Os patches próprios de cada servidor são publicados
  a partir de `Data/Patches`, ou sem comandos pelo painel web, em
  *Editor do servidor > Versão e patches*. Dá para jogar enquanto baixa. O launcher traz
  cinco temas e aprende com o ConnectServer o site, as notícias e os
  servidores. Com `RequireLauncher` o cliente só abre pelo launcher. Veja
  [Launcher](docs/launcher.pt-BR.md) e
  [Patches do launcher](docs/parches-del-launcher.md).
- **MU-Guard**, proteção do cliente (desligada por padrão):
  - ticket no login e guardião que vigia o processo;
  - detecção de ferramentas e builds aceitos com desafio de memória;
  - verificação de arquivos contra `Data/Guard/Files.txt`;
  - limite de jogos abertos por PC;
  - avisos e bans com seu painel no site.

  O GameServer ganha `CheckClockHack`, que detecta speedhack pelo ritmo do
  relógio do cliente. Veja [MU-Guard](docs/mu-guard.md).
- **Autoridade do servidor.** O servidor decide:
  - as receitas do Chaos, com receitas adicionadas em
    `Data/ChaosMix/Recipes.toml` e seu editor no painel;
  - requisitos, durabilidade e preços dos itens;
  - o dano dos skills e os requisitos reais de pergaminhos e orbes;
  - as quests;
  - a taxa do baú (`WarehouseTaxRate`, `WarehouseLockTax`);
  - o dano físico do painel de personagem.
- **Conteúdo cifrado.** Os `.toml` de `Content/` viajam em pacotes cifrados.
- **Cliente só de 64 bits**, com SDL3 e WebGPU (OpenGL de reserva) no
  Windows e no Linux.
- **Versão web do cliente** em `/jugar` do site, com controles de toque e
  controle de jogo, e entrada com a sessão do site.
- **Modo de controle e ajustes para o Steam Deck.**
- Sem filtro de palavras no chat nem nos nomes.
- Correções:
  - o Dinorant levantava o personagem na zona segura;
  - jogar no chão a partir do baú deixava o item no inventário;
  - as peças de armadura no chão apareciam em outra altura;
  - a cota de acertos dos skills de área não se acumulava;
  - duas texturas que nunca eram liberadas.

**Compatibilidade: o protocolo passa para a versão 15.** O CSimpleModulus sai
dos pacotes C3/C4, então um cliente anterior à 0.97.50 não entra neste
servidor, nem um cliente 0.97.50 em um servidor anterior. Com o launcher, os
jogadores se atualizam sozinhos.

### Como atualizar a partir da 0.97.46

O banco de dados não exige passos: as tabelas novas (MU-Guard e o site) são
criadas ao iniciar.

1. **Imagens:** `pull` como na 0.97.46, ou as imagens com tag `0.97.50`.
   O `docker-compose.yml` adiciona o volume `mu_patches` e as variáveis
   `MU_UPDATE_*`, `MU_LAUNCHER_*`, `MU_GUARD_*` e `MU_WEB_GATEWAY_KEY`. Todas
   começam desligadas.
2. **Volumes:** `Data/` é um volume, então os arquivos novos não chegam
   sozinhos. Copie desta versão:
   - `Data/Text/*/` (`Client.txt`, `Item.txt`, `Skill.txt` e o novo
     `GlobalText.txt`);
   - `Data/ChaosMix/Recipes.toml`, opcional: sem ele não há receitas
     adicionadas.

   As chaves novas de `GameServerInfo - Common.dat` (`CheckClockHack*`,
   `WarehouseTax*`) e de `ConnectServer.ini` (`[Launcher]`) têm valores padrão
   se faltarem.
3. **Cliente:** distribua o cliente 0.97.50, compilado com `ServerPublicKey`,
   pelo launcher ou à mão. Clientes anteriores não entram.

**Pterodactyl:** importe o egg desta versão, que traz as variáveis do launcher
e do MU-Guard. Depois selecione `0.97.50` em `MU_RELEASE_TAG` e substitua os
binários como na 0.97.46.

## Novidades da 0.97.46

- **Segurança: identidade do servidor.** São corrigidas quatro falhas do cliente
  que vinham da 0.97.45, então convém distribuir o cliente novo:
  - um `server.pub` editado em `User/Cache` substituía a chave compilada em
    `ServerPublicKey`;
  - uma recusa falsa antes do handshake deixava a conexão sem cifrar, com a
    conta e a senha legíveis, com ou sem chave compilada;
  - com chave compilada, o ConnectServer podia responder sem cifrar;
  - numa instalação limpa, o primeiro contato não guardava a chave.

  Compile o cliente com a chave do seu servidor em `ServerPublicKey`: sem ela,
  um proxy montado pelo próprio jogador pode se passar pelo servidor. Veja
  [Identidade do servidor](docs/identidad-del-server.md).
- **Tooltip de itens a partir do servidor.** As opções dos itens
  (`ItemOption.txt`) e as porcentagens de asas e helpers
  (`GameServerInfo - Character.dat`) chegam no catálogo. A Sorte já não mostra
  `+0%`, e o reflexo, as asas de 2.º nível, a vida e a mana ao matar e o
  Dinorant mostram o que o servidor aplica (#203).
- **Água e iluminação melhoradas (WebGPU):** mar do login com ondas e reflexos,
  água dos mapas com ondulações e reflexos, luzes por pixel, brilho, céu com a
  câmera 3D e efeitos debaixo d'água em Atlans. Os perfis por mapa estão em
  `Content/map/maps.toml` e tudo se desliga em *Avançado > Iluminação*.
- Correções, também com OpenGL: ao trocar de mapa ficavam peixes de Atlans e
  pedras flutuando em Devias; a largura do Mana Shield; faixas do Flame e o
  contorno do Hellfire. As luzes duram um tick, como na 0.97k.

**Compatibilidade:** o protocolo não muda (versão 13). Um cliente 0.97.45 entra
num servidor 0.97.46 (sem os tooltips novos) e um cliente 0.97.46 num servidor
0.97.45 (com os valores da 0.97k). As correções de segurança estão no cliente.

### Como atualizar a partir da 0.97.45

O banco de dados não muda.

1. **Imagens:** `pull` como na 0.97.45, ou as imagens com tag `0.97.46`.
2. **Volumes (opcional):** copie `Data/Text/*/Client.txt` desta versão (textos
   81 a 93: tooltips e opções de iluminação). Sem eles, o cliente usa seus
   textos embutidos.
3. **Cliente:** compile-o com `ServerPublicKey`, a chave que o GameServer
   escreve no log ao iniciar (`[ServerIdentity] Clave publica`).

**Pterodactyl:** selecione `0.97.46` em `MU_RELEASE_TAG` e substitua os
binários como na 0.97.45.

## Novidades da 0.97.45 — Fase 5, primeira parte

Esta versão traz a primeira metade da Fase 5: conteúdo compartilhado entre
cliente e servidor, autoridade do servidor e segurança. A 0.97.50 a conclui.

- **Canal cifrado.** O tráfego entre o cliente e o GameServer, e também com o
  ConnectServer, vai cifrado e autenticado (XChaCha20-Poly1305 com chaves
  X25519 assinadas com Ed25519). Cada servidor tem sua identidade em
  `Data/Keys/ServerIdentity.key`, que o GameServer gera sozinho na primeira vez;
  o cliente lembra a chave pública de cada servidor e com ela verifica também o
  catálogo. Veja [Identidade do servidor](docs/identidad-del-server.md).
- **O cliente se organiza por conteúdo.** `Data/` vira `Content/` (uma pasta por
  item, monstro, NPC, set, mapa e efeito, cada uma com seu `.toml`) e `System/`
  (o mínimo para iniciar). As configurações, o cache e os logs do jogador vão
  para `User/`. Os packs do jogador ficam em `Packs/`, e as versões `-hd` e
  `-uhd` de uma textura, ao lado da clássica. O cliente agora traz um pacote de
  texturas HD ×2. Uma instalação antiga é migrada com
  `client/tools/migrar_data.py` (veja abaixo).
- **Conteúdo do cliente a partir do servidor.** Na tela do logo, o cliente
  compara seus `.toml` com os de `Data/ClientContent` do servidor e baixa os que
  não coincidem. Se o ConnectServer não responder, segue com o que tem.
- **Mais dados no catálogo:** gates, mana, AG e alcance das skills, empilhamento
  e preços de itens, lista de `/move` e música por mapa. O cliente guarda um
  cache e o servidor só manda o que mudou.
- **Dados do servidor em TOML.** Por mapa em `Data/Maps/NN-Nome/` (`Map.toml`,
  `Zones.toml`, `Gates.toml`, `Spawns.toml`, `Drops.toml`), itens por seção em
  `Data/Items/` e invasões em `Data/Events/Invasions/`. Os `.txt` de sempre
  continuam sendo lidos quando os TOML não existem. Os spawns são recarregados
  a quente só nos mapas que mudaram.
- **Autoridade do servidor:** orçamento de movimento, controle de velocidade de
  ataque e de auto-poções, limite de pacotes por segundo por conexão, linha de
  visão opcional para as skills de área, rejeições explícitas que o cliente
  mostra, `AllowableIpList` também no Linux e consultas SQL escapadas.
- **Pacotes mais completos:** vida dos monstros, CharSet expandido para os itens
  custom, stats em um só bloco, detalhe dos próprios buffs (o painel C mostra o
  que cada um soma), horários de eventos e velocidade de ataque dos outros
  jogadores.
- **Sinal de GM e administrador** sobre a cabeça, conforme o nível em
  `Util/GameMaster.txt`: 1 é GM e 2 ou mais, administrador.
- **Invocações da elfa:** escalonamento, orbes +7 a +10 e painel no admin.
- **Painel web:** editor por mapa, com os spawns em modo visual e em texto.
- **Receitas do Chaos adicionadas** em `Data/ChaosMix/Recipes.toml`, com sua
  página no painel web.
- **Fontes:** coleções `.ttc`, fontes CJK do sistema e negrito simulado quando a
  família não o tem.
- **Release sem ferramentas de teste.** `debug.log` e `fonts.log` ficam em
  `User/` e são apagados ao sair se a sessão não teve erros, como o
  `MuError.log` do original.
- Correções: peixes de Atlans, um nome longo sobrescrevia a classe do
  personagem no x64, o auto-equipar de flechas deixava um pack fantasma, pickup
  com o inventário cheio, posição depois de um `/move`, botão de fechar do
  painel de guild e o Arena Guard na entrada do estádio.

**Compatibilidade: server 0.97.45 ↔ cliente 0.97.45.** O protocolo passou para a
versão 13 e é negociado ao conectar: com um cliente ou servidor de outra versão,
o login mostra *"versão incorreta"*. Atualize os dois juntos.

### Como atualizar a partir da 0.97.43

O banco de dados não muda.

1. **Imagens.** Com o compose de imagens publicadas:

   ```bash
   docker compose -f docker-compose.images.yml pull mu-server mu-web mu-editor
   docker compose -f docker-compose.images.yml up -d
   ```

   Para fixar a versão, use as imagens com tag `0.97.45`.
2. **Volumes.** Não é preciso mexer neles para o servidor funcionar: tudo o que é
   novo é opcional e o que faltar usa os valores de antes. A partir dos arquivos
   desta versão você pode integrar:
   - `GameServer/DATA/GameServerInfo - Common.dat`: os controles de autoridade
     (`MoveCheck=2` com `MoveCheckBudget` e `MoveCheckTileTime`,
     `CheckSpeedHack=1`, `CheckAutoPotionHack=1`, `AttackCheck=2`,
     `SkillLineCheck`, `PacketRateCheck` e `PacketRateMax`). Os valores do
     arquivo foram medidos contra o cliente.
   - `Data/Maps/`, `Data/Items/` e `Data/Events/Invasions/`: os dados em TOML.
     Para passar os seus sem perder mudanças, gere-os a partir dos seus `.txt`
     com `mu-data import-maps`, `import-zones`, `import-gates`,
     `import-spawns`, `import-drops`, `import-items` e `import-invasions`, e
     revise-os com o `check-` de cada um.
   - `Data/ClientContent/`: só se quiser distribuir `.toml` do cliente a partir
     do servidor. Veja `Data/ClientContent/LEEME.md`.
   - `Data/Text/*/Client.txt`: textos novos do cliente.
   - `Data/Skill/Skill.txt`: as invocações 37 a 40 da elfa.
3. **Cliente.** Compile-o a partir de `client/` com seu endereço e suas opções,
   como sempre (veja o [README do cliente](client/README.pt-BR.md)). O cliente
   novo não traz mais `Data/`, e sim `Content/` e `System/`. Se você tinha
   distribuído um cliente com `Data/` e mudanças suas dentro, coloque esse
   `Data/` ao lado do `main.exe` na pasta do cliente novo e rode
   `python client/tools/migrar_data.py --cliente <essa pasta>`: sem outras
   opções mostra o que faria e com `--aplicar` faz. O que for igual a uma versão
   oficial é apagado, e o que você mudou vai para `Packs/datos-anteriores/`, que
   o cliente continua lendo. Sem migrar, um `Data/` antigo continua sendo lido
   como última camada, por compatibilidade.

**Pterodactyl:** selecione `0.97.45` em `MU_RELEASE_TAG`. A imagem de runtime
não muda. Com o servidor parado, extraia o arquivo da sua arquitetura numa pasta
temporária, substitua os binários (`ConnectServer`, `JoinServer`, `DataServer`,
`GameServer`, `mu-data`, `mu-trace`) e o `start.sh`, e mantenha seu `Data/` e
seus INI.

## Novidades da 0.97.43

- **Textos traduzidos em UTF-8.** Os `.bmd` de `Data/Local` eram sempre
  convertidos a partir do Windows-1252, e uma tradução em UTF-8 (em chinês, por
  exemplo) saía quebrada. Agora o UTF-8 é respeitado (#48).
- **Senhas com bcrypt.** As contas novas e as que trocam de senha são salvas com
  bcrypt; as antigas são convertidas sozinhas no próximo login. `GlobalPassword`
  vem vazia (desligada).
- **Mais controles do servidor:** janelas de NPC, reparar, jogar itens e
  confirmar um trade exigem estar perto; o caminho do cliente e o intervalo do
  ataque normal são validados, em modo observar.
- **Spawns por mapa (opcional)** em `Data/Maps/NN-Nome/Spawns.toml`, com as
  invasões em `Data/Events/Invasions/Spawns.toml`, editáveis pelo painel.
- **Invasões:** aviso no chat de cada monstro morto, vivos por mapa no painel
  de eventos (H) e as bolsas dos dourados corrigidas.
- **Emotes** da 5.2 e `/fortnite`, com som; **`mu-trace`** para ver os pacotes e
  as decisões do GameServer (Linux); **MinGW** para o servidor e o cliente.

**Compatibilidade:** o protocolo não muda, os clientes anteriores entram. A
coluna `memb__pwd` passa a 60 bytes (`Migrate-password-hash.sql` ou o painel).

## Novidades da 0.97.42

- **Exploits do servidor:** duplicar zen no trade, a Chaos Machine sem seu NPC
  ou com o flag 5, andar com itens carregados na máquina e expulsar membros de
  outra guild.
- **Skills de área sem limite de alvos.** Evil Spirit, Triple Shot, Twisting
  Slash, Rageful Blow, Death Stab, Power Slash e Fire Slash acertam tudo o que
  está no seu raio, não os 10 primeiros da lista. O ataque de área dos monstros
  continua em 5 jogadores.
- **Mobs de `/makemob`:** ao morrer não ocupam mais a lista de alvos dos
  jogadores próximos durante 30 minutos.
- **Cliente:** pools de efeitos, joints, partículas e sprites maiores; com
  muitos monstros na tela, os ataques deixavam de aparecer.

**Compatibilidade:** o protocolo não muda. Para acertar mais de 5 alvos por
pacote é preciso o cliente 0.97.42.

## Novidades da 0.97.41

Primeira Release do monorepo: cliente e servidor saem do mesmo repositório.

- **WebGPU:** com 100 personagens lançando skills, o cliente passa de 40 para
  cerca de 80 FPS (brilho dos itens na GPU, dados de desenho indexados e buffer
  de staging próprio).
- **Erros gráficos** no `debug.log` com um código fixo (`[WGPU-E1]` a
  `[WGPU-L2]`); `GraphicsValidation=1` em `[Window]` para reportá-los.
- **Painel web** sem vulnerabilidades conhecidas (15 alertas fechados) e no
  **Node 24**.
- **Compose:** numa instalação nova, o banco ficava sem tabelas.

**Compatibilidade:** com o servidor 0.97.40; o protocolo não muda.

## Novidades da 0.97.40 — conclusão da Fase 4

- **Texto em UTF-8 de ponta a ponta.** O servidor deixa de converter para
  Windows-1252: o que o jogador digita é o que fica salvo e o que os outros
  veem. Nomes de personagem e guild em qualquer escrita (10 e 8 caracteres,
  validados e normalizados em NFC), e chat, sussurros, avisos de guild e `/post`
  de até 200 bytes. O banco passa a `utf8mb4`.
- **Protocolo 0.97.40.** Nomes de personagem de 40 bytes e de guild de 32, e
  chat de 200. Os pacotes que com esses tamanhos passam de 255 bytes (lista de
  personagens, party, ranking do Devil Square) usam header C2.
- **Textos traduzidos enviados pelo servidor.** Ao entrar, cada cliente recebe
  no seu idioma os nomes de itens, monstros e skills, as linhas de tooltip dos
  itens custom e os textos próprios do cliente. Veja
  [Textos e idiomas](#textos-e-idiomas).
- **Painel web:** editor de traduções (`Data/Text`) e editor de itens custom
  (efeitos, pose, tooltip e pets de `Data/Custom/Items` e `Data/Custom/Pets`),
  os dois com a mesma validação do servidor; troca de senha, Turnstile e
  ordenação de contas no painel de administração.
- **Barra de buffs do cliente:** o servidor manda a cada jogador o tempo
  restante de cada efeito, seus valores e quem o lançou (F3:F1).
- **Névoa por mapa:** além das cores, o `MapFog.txt` aceita a distância de
  início e fim da névoa de cada mapa (F3:E9).
- **MySQL pela API em C.** JoinServer e DataServer usam `mysql.h`: no Linux,
  `libmysqlclient`; no Windows, o MariaDB Connector/C compilado estático. Não
  fica nenhuma DLL do MySQL junto aos servidores.
- Correções: a pontuação do ranking do Blood Castle chegava deslocada dois
  bytes; o pacote de recall (C3:B0) tinha o layout errado com GCC; Rena e Stone
  empilham (`ItemStack.txt`).

**Compatibilidade: server 0.97.40 ↔ [cliente 0.97.40](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.40).**
Atualize os dois juntos: o cliente 0.97.30 lê os pacotes com os tamanhos antigos
e não entra num servidor 0.97.40, e vice-versa.

### Como atualizar a partir da 0.97.30

Esta versão **muda o banco de dados**. Faça um backup antes de começar.

1. **Banco de dados.** Siga o [guia de migração para utf8mb4](docs/utf8mb4-migracion.md)
   (em espanhol): backup, parar `mu-server` e `mu-web`, e rodar
   `Migrate-utf8mb4.sql`, `Migrate-0.97.40.sql` e `Procedures.sql`. Se o seu
   banco já estava em `utf8mb4`, bastam os dois últimos. O script para sem mexer
   em nada se dois nomes ficariam iguais com a collation nova.
2. **Imagens.** Com o compose de imagens publicadas:

   ```bash
   docker compose -f docker-compose.images.yml pull mu-server mu-web mu-editor
   docker compose -f docker-compose.images.yml up -d
   ```

   Para fixar a versão, use as imagens com tag `0.97.40`.
3. **Volumes.** O pull não atualiza um volume persistente. Integre no seu, a
   partir dos arquivos desta versão:
   - `GameServer/Data/GameServerInfo - StartUp.dat`: mude `ServerVersion` para
     `0.97.40`. **Sem isso, o cliente novo não entra** (*"versão incorreta"*).
   - `Data/Text/`: a pasta inteira (`Eng`, `Spn`, `Por`). Sem ela tudo funciona,
     só que sem traduções.
   - `Data/Message_Spn.txt` e `Data/Message_Por.txt`: agora estão em UTF-8. Se
     você os modificou, converta sua cópia de Windows-1252 para UTF-8.
   - `Data/Item/ItemStack.txt`: a linha `14,021` (Rena e Stone).
   - `Data/Custom/Encoder/MapFog.txt`: opcional, o bloco novo de distâncias.
     Sem ele, cada mapa usa 2000 a 2700 como antes.

**Pterodactyl:** selecione `0.97.40` em `MU_RELEASE_TAG` e atualize também a
imagem de runtime, que agora instala `libmysqlclient21`. Com o servidor parado,
extraia o arquivo da sua arquitetura numa pasta temporária, substitua os quatro
binários e o `start.sh`, e integre os arquivos de Data acima mantendo seus INI.
A migração do banco é a mesma.

### Textos e idiomas

O cliente informa seu idioma ao servidor ao conectar (`[Language]
LangSelection` do cliente: `Eng`, `Spn` ou `Por`), e o servidor manda as
traduções desse idioma junto com o catálogo de conteúdo. Ficam em
`server/MuServer/Data/Text/<idioma>/`:

| Arquivo | O que traduz | Índice |
|---|---|---|
| `Item.txt` | nomes de itens | seção e índice de `Item/Item.txt` |
| `Monster.txt` | nomes de monstros e NPCs | índice de `Monster/Monster.txt` |
| `Skill.txt` | nomes de skills | índice de `Skill/Skill.txt` |
| `Tooltip.txt` | linhas do tooltip dos itens custom | item e número da linha do JSON de `Custom/Items` |
| `Client.txt` | textos próprios do cliente (opções, painel de eventos, barra de buffs, título da janela) | o número de cada texto; o comentário de cima diz qual é |
| `GlobalText.txt` | textos da interface original (os do `Text.bmd` do cliente: janelas, NPCs, Chaos, avisos) | a linha do `Text.bmd`; as originais estão em `Data/Text/Reference/<idioma>/GlobalText.txt` |

O que não estiver traduzido o cliente resolve com seus próprios arquivos, então
um arquivo vazio não quebra nada. Regras, que o servidor e o editor verificam:

- UTF-8 sem BOM, uma linha por texto, sem aspas nem quebras de linha dentro.
- Até 63 bytes por nome de monstro, 59 por linha de tooltip e 299 por linha do
  `GlobalText.txt`. Os nomes de itens e skills e os textos do `Client.txt` não
  têm limite.
- No `Client.txt`, os `%d`/`%s`/`%u` de cada linha precisam ser os mesmos do
  inglês e na mesma ordem: senão o cliente descarta a linha. No
  `GlobalText.txt`, os da linha original do mesmo idioma.
- Os textos de antes de conectar (login, seleção de servidor) saem sempre do
  `Text.bmd` do cliente: o servidor só os manda ao entrar.

Dá para editar à mão ou pelo **editor de traduções** do painel web, que mostra
o nome atual ao lado da tradução e recarrega o servidor ao salvar.

## Novidades da 0.97.30 — conclusão da Fase 3

- O servidor compila com CMake no Windows x64, Linux x64 e Linux ARM64 (só 64 bits). O CI cobre os três em Debug e Release.
- O MySQL Connector/C++ é baixado no configure com versão e hash fixos; seus binários não são mais versionados.
- Correções da largura de ponteiro em callbacks de sockets, IOCP e timers, necessárias para x64.
- Fila de envio ampliada para o catálogo de itens que o servidor envia no login.
- Comandos GM para antecipar Blood Castle, Devil Square, Golden Archer Bingo e invasões sem reiniciar o servidor.

**Compatibilidade: server 0.97.30 ↔ [cliente 0.97.30](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.30).**

### Como atualizar da 0.97.20

Com Docker, atualize apenas o servidor:

```bash
docker compose -f docker-compose.images.yml pull mu-server
docker compose -f docker-compose.images.yml up -d --no-deps mu-server
```

Para fixar a versão, use a imagem `emapupi/mu-linux-97k:0.97.30` (amd64 e arm64). O pull não atualiza um volume persistente: adicione ao seu `Data/Command.txt` as quatro linhas dos novos comandos GM, como explicado em [Administração](#administração-eventos-gm-e-recargas). MySQL, o site e o editor não mudam.

**Compilando a partir do código (`docker-compose.yml`):** o serviço MySQL passa da imagem `mysql:5.7` para `mysql:8.4.11`, a mesma versão da imagem publicada. Um volume criado com 5.7 não inicia com 8.4: antes de atualizar, siga o [guia de migração para 8.4](docs/mysql-8.4-upgrade.md). O compose de imagens publicadas já usava 8.4 e não muda.

**Pterodactyl:** selecione `0.97.30` em `MU_RELEASE_TAG`. Em instalações existentes, com o servidor parado, extraia o arquivo da sua arquitetura deste Release em uma pasta temporária, substitua os quatro binários e o `start.sh`, e adicione as linhas do `Command.txt`, mantendo seus INI e Data.

### Compilar e executar no Windows (sem Docker)

1. Requisitos: Visual Studio 2022 ou 2026 com "Desenvolvimento para desktop com C++" (toolset v143, inclui CMake) e MySQL 8.
2. Compilar a partir da pasta `server`:

   ```
   cmake --preset windows-x64-release
   cmake --build --preset windows-x64-release --parallel 4
   ```

   Os executáveis ficam em `server/Source/MuServer/bin/Release/`.
3. Copiar cada executável para a sua pasta em `server/MuServer/`, junto ao seu `.ini`:
   - `ConnectServer/ConnectServer.exe` → `server/MuServer/ConnectServer/`
   - `GameServer/GameServer.exe` → `server/MuServer/GameServer/` (lê os dados de `server/MuServer/Data/`)
   - `MYSQL/JoinServer/JoinServer.exe` → `server/MuServer/MySQL/JoinServer/`
   - `MYSQL/DataServer/DataServer.exe` → `server/MuServer/MySQL/DataServer/`

   Não é preciso copiar nenhuma DLL do MySQL: o conector fica compilado dentro do JoinServer e do DataServer.
4. Banco de dados: executar `server/MuServer/MySQL/DB/CreateDatabase.sql` e depois `PoblateDatabase.sql`. O usuário padrão é `admin` / `asd123`; se usar outro, altere em `DataServer.ini` e `JoinServer.ini`.
5. Em `server/MuServer/ConnectServer/ServerList.dat`, colocar o IP do servidor (`127.0.0.1` para testar no mesmo PC).
6. Iniciar nesta ordem: DataServer, JoinServer, ConnectServer e GameServer.

O cliente tem o endereço `mu.server-pups.space` compilado. Para apontá-lo para um servidor próprio sem recompilar, adicione a linha `127.0.0.1 mu.server-pups.space` em `C:\Windows\System32\drivers\etc\hosts` (como administrador) e remova-a ao terminar.

#### Dependências no Windows

O servidor só compila em 64 bits: os builds x86 do MuEmu original (e a sua solução MSBuild) foram removidos. Também existe `windows-x64-debug`. O JoinServer e o DataServer falam com o MySQL pela API em C (`mysql.h`): o CMake baixa o código-fonte do **MariaDB Connector/C 3.4.11** (SHA256 fixado em `server/cmake/MuMySQLPackages.cmake`) e o compila como biblioteca estática, com Schannel para TLS. Por ser API em C, funciona igual com MSVC e MinGW. O MySQL 8.4 autentica com `caching_sha2_password`, que exige TLS; o conector o solicita sem verificar o certificado autoassinado do server. No Linux usa-se o `libmysqlclient-dev` (ou `libmariadb-dev`) do sistema. A primeira configuração precisa acessar o GitHub.

O CI compila os quatro serviços para Windows x64 e Linux x64/ARM64, em Debug e Release. ARM64 continua apenas compilado, sem validação em jogo. A Fase 3 corrige larguras de ponteiros em callbacks, IOCP e timers, e usa uma fila de envio de 256 KiB para o catálogo de login; cada pacote continua limitado a 8 KiB. O teste local de Windows x64 incluiu login, jogo, reset, compra/venda e máquina de Chaos; não foi um teste de carga.

#### Compilar com MinGW

Os quatro serviços e o `mu-data` também compilam com MinGW-w64 (GCC), em x64. O preset é para compilação cruzada a partir do Linux; no Debian/Ubuntu são necessários `g++-mingw-w64-x86-64-posix` e `ninja-build`:

```sh
cd server
cmake --preset mingw-x64-release
cmake --build --preset mingw-x64-release --parallel 4
```

Os `.exe` ficam em `server/out/build/mingw-x64-release/bin/` e saem estáticos: não pedem as DLL do toolchain. Copie-os para `server/MuServer/` como os do MSVC. Compilar com MSYS2 no Windows ainda não foi testado.

### Administração: eventos GM e recargas

Somente GM de nível 1 ou superior, pelo chat do jogo:

| Comando | Evento |
| --- | --- |
| `/tamastart` | Tamachan |
| `/bcstart` | Blood Castle, todos os níveis |
| `/dsstart` | Devil Square, todos os níveis |
| `/bingostart` | Golden Archer Bingo |
| `/invasionstart <indice>` | `index` da invasão em `server/MuServer/Data/Events/Invasions/Invasions.toml` (ou, num servidor sem esse arquivo, o índice de `Event/InvasionManager.dat`) |

Agendam uma única execução aproximadamente dois minutos depois, sem alterar os horários do arquivo nem reiniciar eventos ativos. BC/DS também rejeitam o pedido quando a entrada já está aberta. Iniciar uma invasão não reinicia as outras. O evento deve estar habilitado. Os novos comandos registram o pedido e o resultado em `COMMAND_LOG`.

Em instalações existentes, adicione as quatro novas linhas de `server/MuServer/Data/Command.txt` depois de `/tamastart` e antes de `end`, nesta ordem: bcstart, dsstart, bingostart, invasionstart. A ordem determina o ID; preserve as outras configurações.

#### Exemplo: recarregar lojas pelo Docker

Digitar apenas `shop` ou `/reload shops` no console **não funciona**: o GameServer Linux não lê comandos de stdin. No terminal do host, na pasta do Compose:

```sh
docker compose exec -T mu-server sh -c 'printf "shop\n" > "${MU_DATA_PATH:-/opt/mu/Data}/EditorReload.flag"'
```

Se você já estiver no shell do contêiner do servidor:

```sh
printf 'shop\n' > "${MU_DATA_PATH:-/opt/mu/Data}/EditorReload.flag"
```

O servidor consome `EditorReload.flag` em cerca de 10 segundos. Confira `Shop reloaded by editor flag` no log. Para instalações com imagens, acrescente `-f docker-compose.images.yml` ao `docker compose`. Sem Compose, substitua `docker compose exec -T mu-server` por `docker exec <conteiner>`.

Tokens aceitos: `all`, `common`, `shop`, `monster`, `move`/`gate`, `quest`, `util`, `item`, `skill`, `event`, `eventitembag`, `chaosmix`, `command`, `custom`, `character`, `map`, `hack`. Separe vários tokens com espaços ou vírgulas. Espere o consumo de um pedido antes de enviar outro. `event` e `all` reinicializam eventos: não os use para antecipar um evento nem durante um evento ativo. O Windows mantém as recargas pelo menu.

## Novidades da 0.97.20 — conclusão da Fase 2

**Compatibilidade: server 0.97.20 ↔ [cliente 0.97.20](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.20).** Atualize os dois juntos: o formato estendido de itens não é compatível com clientes anteriores nem com o Main.dll histórico.

- Ao entrar, o servidor envia o catálogo de itens, monstros, efeitos, pets e tooltips. O cliente recebe as definições e mantém os modelos e texturas em seus arquivos locais.
- Cada seção aceita novos índices 32..511 e formato de 7 bytes. A coluna **Comportamento** reutiliza a lógica de um item clássico em ataques, skills, combinações e eventos.
- Os JSON de itens definem efeitos, pose no inventário e textos do tooltip. O equipamento custom também aparece nos outros jogadores e na seleção de personagens.
- Os pets são configurados em JSON. Inclui **Pet Rudolph (13,400)**, que voa até o zen próximo e o recolhe sob controle do servidor.
- Os arquivos de customs do Encoder da DLL continuam sendo aceitos como entrada do catálogo.
- Corrigida a ordem de leitura da seção e do índice em `ItemOption.txt` no GCC, que impedia o aparecimento de Triple Shot.

### Como atualizar da 0.97.00

Faça backup dos arquivos de Data antes de integrar os exemplos. Não apague os volumes nem substitua suas configurações personalizadas completas.

Com Docker e o compose de imagens, atualize apenas o servidor:

```bash
docker compose -f docker-compose.images.yml pull mu-server
# Integre os arquivos de Data abaixo antes de iniciar o novo servidor.
docker compose -f docker-compose.images.yml up -d --no-deps mu-server
```

O compose usa `latest`; para fixar a versão, altere apenas a imagem de `mu-server` para `emapupi/mu-linux-97k:0.97.20`. As imagens suportam `linux/amd64` e `linux/arm64`.

**O pull da imagem não atualiza um volume persistente.** A partir de `server/MuServer/Data` desta versão, integre os arquivos ao volume `/opt/mu/Data`:

- `Custom/Items/`: `03_000.json` (pose da Light Spear) e `13_400.json` (pose e tooltip do Rudolph).
- `Custom/Pets/13_400.json`: movimento e coleta de zen do Rudolph.
- `Custom/Encoder/`: `CustomBow.txt`, `CustomGlow.txt`, `CustomItem.txt`, `CustomMonster.txt`, `ItemPosition.txt` e `MapFog.txt`. Mescle as entradas custom existentes em vez de sobrescrevê-las.
- `Item/Item.txt`: adicione a linha **400 dentro da seção 13** desta versão, se ainda não existir. Preserve as demais linhas. Se já utiliza 13,400, resolva o conflito antes de incorporar o exemplo.

Instale também os assets correspondentes no cliente 0.97.20. Reinicie o servidor e confira as mensagens `[ContentCatalog]`, incluindo `13_400.json`, seu tooltip e sua pose. O início deve mostrar `MU Linux server 0.97.20` e o link do cliente compatível.

**MySQL, web e editor não mudam nesta versão:** não há migração de esquema nem necessidade de reconstruir suas imagens. Se sua instalação ainda usa MySQL 8.0, a [migração anterior para 8.4](docs/mysql-8.4-upgrade.md) é uma tarefa separada.

**Pterodactyl:** importe o egg de servidor atualizado, que aceita `0.97.20` sem `v`, e configure esse valor em `MU_RELEASE_TAG`. A imagem de runtime do Pterodactyl contém apenas dependências: atualizá-la não altera os binários do volume. Em instalações existentes, pare o servidor e extraia `mu-linux-97k-server-amd64.tar.gz` ou `mu-linux-97k-server-arm64.tar.gz` deste Release em uma pasta temporária; atualize os quatro binários e `start.sh`, e integre Data como acima, preservando seus INI. Não reinstale sem revisar: o instalador também extrai configurações e dados. Os eggs de web e MySQL não precisam mudar. Os arquivos por arquitetura devem estar anexados ao Release antes da instalação desta versão.

### Como adicionar itens custom

O servidor é a fonte das definições; o cliente só precisa dos modelos `.bmd` e das texturas. O cliente baseado em sources não exige regenerar `item.bmd` ou `ClientInfo.bmd`.

1. Adicione a linha do item à sua seção em `Data/Item/Item.txt`. Para índices 32..511, informe o item clássico imitado em **Comportamento** (por exemplo `00,020`). Copie uma linha completa da seção e ajuste os atributos; não use uma linha abreviada com `...`.
2. O resto do item (modelo, brilho, arco, asa, pose, efeitos, tooltip, pet, empilhamento e preço) vai em `Data/Items/NN-seção.toml`, numa tabela com o seu índice: `[020]` é o item `0,20`. O cabeçalho de cada arquivo lista as chaves; o `13-helpers.toml` tem o exemplo completo do Rudolph (`13,400`).
3. O modelo vai no cliente, na pasta do item: `Data/Item/NN-seção/III/` (o `.bmd` e suas texturas). Com `model = { name = "..." }` o server o procura ali.
4. Revise com `mu-data validate /opt/mu/Data`, reinicie o servidor e entre novamente para receber o catálogo. Com permissão de GM, teste Rudolph usando `/make 13 400`.

Um server com os arquivos antigos (`Custom/Encoder`, `CustomWing.txt`, `ItemStack.txt`, `ItemValue.txt`, `Custom/Items` e `Custom/Pets`) continua lendo-os enquanto `Data/Items` não tiver nenhum arquivo de seção. Para passar para o formato novo: `mu-data import-items /opt/mu/Data` e `mu-data check-items /opt/mu/Data`.

Consulte os [exemplos completos e caminhos dos assets do cliente](client/README.pt-BR.md#como-adicionar-itens-custom).

## Base e referência

Baseado nas sources do Kayito.

[![Ver README original do Kayito](https://img.shields.io/badge/README%20original-Kayito-181717?logo=github)](https://github.com/nicomuratona/MuEmu-0.97k-kayito#readme)

## Créditos e objetivos

- Kayito: sources base MuEmu 0.97k; Trifon Dinev: Simple MU Online Templates usado no `mu-web`.
- Servidor Linux nativo com epoll, MySQL sem MSSQL e Docker pronto para VPS.

## Imagens oficiais

- `emapupi/mu-linux-server` (server), `emapupi/mu-linux-web` (web).
- `emapupi/mu-linux-editor` (API do editor), `emapupi/mu-linux-db` (MySQL/init),
  `emapupi/mu-linux-pterodactyl` (runtime do egg).
- A partir da 0.98 as imagens têm esses nomes; as `mu-linux-97k*` ficam com a
  linha 0.97 e suas tags 0.97 também estão copiadas nas novas. Use a tag da
  linha (`0.97` ou `0.98`) em vez de `latest`.

São publicadas sozinhas ao publicar uma Release no GitHub
(`.github/workflows/release.yml`): amd64 e arm64, com o tag da Release e `latest`.
O mesmo workflow anexa à Release os arquivos do Pterodactyl e atualiza o overview
de cada imagem a partir de `.github/dockerhub/`. Dá para repetir para
um tag em *Actions > Release > Run workflow*.

## Update 1 (2026-02-20)

- Editor web para dados, contas, personagens, shops, spawns, gates, configurações, itens, monstros, drops, backups e snapshots.
- Serviço opcional `mu-editor` com recarga automática por `EditorReload.flag`.

## Update 2 (2026-03-26)

- Correções do cliente para staffs, Character Info, guild, macros e quests; drop Divine e Crystal Sword/Morning Star.

## Update 3 (2026-09-20)

- Server: correção do Blood Castle e evento de chuva de joias Tamachan (o cliente baseado nas sources é necessário para vê-lo completamente).
- `MonsterSetBase.txt`: restauração de spawn points normais ausentes e NPCs necessários nos mapas reportados.
- Docker: CMake limitado a um trabalho (`-j1`) para evitar OOM em hosts com pouca memória.
- Arquiteturas: suporte nativo `linux/amd64` e `linux/arm64`, com MySQL 8.4 LTS em ambas.
- Banco de dados: atualização para MySQL 8.4 LTS. Leia o [guia de migração](docs/mysql-8.4-upgrade.md) antes de reutilizar um volume existente.
- ARM64: correção da leitura de scripts e semântica herdada de `char`, evitando parse incorreto e desconexões erradas.
- CI: cada push, pull request e execução manual valida imagem `linux/arm64` e smoke test de início.

## Estado do cliente

O cliente baseado em injeção de DLL está totalmente descontinuado e foi removido deste repositório junto com suas fontes e o executável do Encoder. Use o [cliente baseado em sources](client/), que está neste repositório. Os arquivos antigos continuam disponíveis no histórico do Git. As tabelas de `server/MuServer/Data/Custom/Encoder/` são mantidas porque o catálogo do servidor as utiliza.

## Início rápido

1. Copie `.env.example` para `.env` e configure credenciais, `PUBLIC_IP` e secrets.
2. Inicie a stack:

   ```bash
   docker compose up -d --build
   ```

3. Abra `44405/tcp` e `55901/tcp`. Para limitar conexões por IP no firewall do host, veja [docs/firewall.md](docs/firewall.md) (em espanhol).

Para imagens publicadas sem build:

```bash
docker compose -f docker-compose.images.yml up -d
```

Em ARM com 1 GB de RAM ou menos, ative 2 GB de swap antes do primeiro build. `uname -m`: `x86_64` = amd64, `aarch64` = arm64.

Se algo não inicia (principalmente com o Docker Desktop no Windows: o `.env` que não é aplicado, o cliente parado em "conectando", o editor sem conexão), veja [Problemas frequentes na instalação](docs/problemas-frecuentes.md) (em espanhol).

## Ambiente

`.env` usa `.env.example` como base; altere os valores antes de produção.

- MySQL: `MYSQL_ROOT_PASSWORD`, `MYSQL_USER`, `MYSQL_PASSWORD`, `MYSQL_DATABASE`.
- Servidor: `DB_HOST`, `DB_USER`, `DB_PASS`, `DB_NAME`, `PUBLIC_IP`.
- Web: `WEB_PORT`, `SESSION_SECRET`, `TURNSTILE_SITE_KEY`, `TURNSTILE_SECRET_KEY`, `ADMIN_USER`, `ADMIN_PASS`, `TRUST_PROXY`. `GEOIP_ENABLED` e `ACQUISITION_TRACKING` ficam em `0`: bandeiras de país e origem do cadastro só ligam quando configurados. `GEOIP_ENABLED` precisa do pacote opcional `geoip-lite` (`INSTALL_GEOIP=1` ao construir a imagem). `GEOIP_HIDDEN_COUNTRIES` é uma lista vazia de códigos ISO. `RANKINGS_RESETS_FIRST=1` ordena as listas de nível e classe por resets antes do nível. `WEB_RATE_LIMIT_PER_MINUTE` (600 por padrão) limita as requisições por minuto e por IP; atrás de um proxy precisa de `TRUST_PROXY=1`, senão todos os visitantes compartilham o IP do proxy. `SMTP_HOST`, `SMTP_PORT`, `SMTP_SECURE`, `SMTP_USER`, `SMTP_PASS` e `SMTP_FROM` ativam os códigos por email; `PROTECTION_REMOVAL_HOURS` (72) é a espera para remover a proteção de uma conta quando não há email.
- Dados de teste: `SEED_TEST_DATA`; editor: `EDITOR_ENABLED`, `EDITOR_PORT`, `EDITOR_API_URL`, `EDITOR_MAX_BACKUPS`, `EDITOR_MAX_SNAPSHOTS`.
- Versão web: `MU_WEB_GATEWAY_KEY`, `MU_WEB_ORIGINS`, `MU_WEB_CLIENT_PATH` (veja "Versão web (/jugar)").

Depois de mudar credenciais MySQL, recrie o volume:

```bash
docker compose down -v
docker compose up -d --build
```

## Editor, painel web e notas

O editor opcional usa os volumes internos do `mu-server`:

```bash
docker compose -f docker-compose.yml -f docker-compose.editor.yml up -d --build
```

Todos os `docker compose` precisam usar os mesmos arquivos: um que sobe o `mu-web` sem `docker-compose.editor.yml` o recria sem o editor, e o painel mostra "Editor desabilitado". Para não repetir os `-f`, coloque-os no `.env` (no Windows o separador é `;`):

```bash
COMPOSE_FILE=docker-compose.yml:docker-compose.editor.yml
```

Com as imagens publicadas, `docker-compose.images.yml` já traz o editor e a versão web: `COMPOSE_FILE=docker-compose.images.yml`.

### Versão web (/jugar)

1. Gere uma chave com `openssl rand -hex 24` e coloque em `MU_WEB_GATEWAY_KEY` no `.env`. É a mesma para `mu-server` e `mu-web`; com menos de 16 caracteres o servidor não abre a ponte e a web não conecta.
2. Monte a pasta de `/jugar` no host com `client/tools/web/stage-site.py <build web> <pasta do cliente> web-client`. `MU_WEB_CLIENT_PATH` muda a pasta (por padrão `./web-client`).
3. Recrie os dois serviços com os arquivos de sempre: `docker compose up -d mu-server mu-web`.

A pasta é montada do host, então sobrevive a recriar o contêiner. Não a copie para dentro com `docker cp`: ela se perde na próxima vez que o `mu-web` for recriado, por exemplo ao ativar o editor.

Os dados do servidor (`/opt/mu/Data` e `/opt/mu/GameServer/Data`) ficam nos volumes `mu_data` e `mu_gameserver_data`, com ou sem o editor: o que se edita continua valendo com o editor desligado. Os volumes são preenchidos a partir da imagem ao serem criados e depois não se atualizam sozinhos; ao passar para outra versão, copie os arquivos novos de `Data` à mão, como com as imagens publicadas. Até a 0.97.50, compilando, o servidor usava esses volumes só com o editor ligado e sem ele usava os dados da imagem: se ligar o editor trouxer dados velhos (de uma instalação anterior na mesma pasta), confira a data com `docker volume inspect <projeto>_mu_data --format '{{.CreatedAt}}'` e atualize-os antes.

Ele mantém backups por arquivo e snapshots de `server/MuServer/Data` e `server/MuServer/GameServer/DATA`. `mu-web` oferece registro, login, rankings e notícias na porta externa `8085` (interna `8080`). Admin inicial: `admin / 123456`, com troca obrigatória no primeiro login.

- Senhas: o JoinServer e o painel as guardam com bcrypt (`PasswordHash=1` no `JoinServer.ini`). As antigas (texto ou MD5, conforme `MD5Encryption`) continuam entrando e são trocadas pelo hash no primeiro login de cada conta. `memb__pwd` precisa de 60 bytes: o painel ajusta ao iniciar, ou rode `Migrate-password-hash.sql`.
- `GlobalPassword` (entra em qualquer conta) vem vazia, ou seja, desligada. Se o seu `JoinServer.ini` ainda tiver `XwefDastoD`, apague: é um valor público.
- Salve os TXT do servidor em UTF-8 sem BOM. Desde a 0.97.40 o servidor não converte mais para Windows-1252: um arquivo em ANSI com acentos aparece errado no cliente. Shops ficam em `server/MuServer/Data/Shop/*.txt`; `-1 -1` posiciona `SlotX SlotY` automaticamente.
- Logs: `docker compose logs -f`. Pastas principais: `Source/`, `server/MuServer/`, `docker/`.

## Site e editor 0.97.20

Primeiro acesso a /admin: troca obrigatória de senha e configuração do idioma padrão (ES/EN/PT/UK; o valor inicial continua ES), tema clássico, Elf, Dark Knight ou Dark Wizard e estado da conexão do editor. Alterações posteriores ficam em /admin/settings. Visitantes podem escolher seu idioma pelas bandeiras; isso não altera o idioma do admin/editor nem traduz notícias ou dados do jogo.

As configurações são salvas automaticamente no MySQL (web_site_settings); preserve seu volume. Atualize apenas emapupi/mu-linux-97k-web:0.97.20 e emapupi/mu-linux-97k-mu-editor:0.97.20 e recrie esses serviços. Não é necessário reconstruir o servidor ou MySQL. As telas do editor são servidas pela web; a API do editor mantém o comportamento anterior.
