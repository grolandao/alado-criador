# alado-criador

Dê a um jogador um **Pal montado do jeito que você quiser**, no servidor dedicado de **Palworld no Linux**: espécie, nível, estrelas, IVs,
passivas, golpes, alfa, lucky e apelido. Por comando no chat, por um arquivo pronto ou pela loja do seu site.

> **English:** Give players custom-built Pals on the **Palworld dedicated server (Linux)**, a module for
> [alado-core](https://github.com/grolandao/alado-core) and [alado-comandos](https://github.com/grolandao/alado-comandos). Species, level,
> stars, IVs, souls, passives, moves, work levels, alpha, lucky and nickname, from template files, chat or an HTTP action. Deliveries are
> queued, survive restarts, wait for offline players and full boxes, and never repeat a purchase. Coding agents can start at [`AGENTS.md`](AGENTS.md).

**Conteúdo:** [Comandos](#comandos) · [Os modelos](#os-modelos) · [Como a entrega funciona](#como-a-entrega-funciona) · [Avisos](#avisos) ·
[Instalar](#instalar) · [Vender pela loja](#vender-pela-loja) · [Compilar](#compilar) · [O que foi testado](#o-que-foi-testado) ·
[Licença](#licença)

## Comandos

Todos são só para admin. Quem é admin se define no [`config.json` do alado-comandos](https://github.com/grolandao/alado-comandos#quem-é-admin).

| Comando | O que faz |
|---|---|
| `!darpal <jogador> <modelo ou Pal> [opções]` | dá um Pal |
| `!pals` | janela com os modelos e a fila |
| `!pals <nome>` | procura Pal, passiva e golpe, e mostra o id |
| `!palcancelar <entrega>` | tira da fila um Pal que ainda não chegou |
| `!palrepetir <entrega>` | tenta de novo uma entrega que falhou |
| `!palrecarregar` | lê os arquivos de novo, sem reiniciar |

| Escreva | Quer dizer |
|---|---|
| `!darpal Fulano trabalhador` | o Pal do arquivo `modelos/trabalhador.json` |
| `!darpal Fulano trabalhador nv 80 calado` | o mesmo, no nível 80 e **sem avisar o jogador** |
| `!darpal Fulano Anubis` | um Anubis nível 1, com o resto sorteado pelo jogo |
| `!darpal Fulano Anubis nv 60, 4 estrelas, alfa, iv 100` | montado na hora |
| `!darpal Fulano Lamball lucky fêmea apelido Bolinha` | idem |
| `!darpal Fulano Anubis passivas Lendário + Dedicado, golpes Apocalipse` | no chat valem os nomes em português e inglês |

Nome de jogador com espaço vai entre aspas: `!darpal "Fulano de Tal" trabalhador`. Quase sempre basta um pedaço do nome.

## Os modelos

Cada Pal pronto é **um arquivo pequeno** na pasta `AladoCriador/modelos/`. Já vêm quatro: `trabalhador` (Anubis de base), `lutador`
(Shadowbeak), `montaria` (Jetragon) e `mascote` (Lamball lucky).

Para criar o seu, faça `modelos/guerreiro.json`:

```json
{
  "descricao": "Anubis de combate",
  "especie": "Anubis",
  "nivel": 60,
  "estrelas": 4,
  "talentos": { "vida": 100, "ataque": 100, "defesa": 100 },
  "passivas": ["Legend", "Noukin"],
  "golpes": ["Unique_Anubis_GroundPunch", "Apocalypse"]
}
```

Digite `!palrecarregar` e use: `!darpal Fulano guerreiro`. Se algo estiver errado, uma janela diz o arquivo e o que corrigir.

**Nos arquivos, espécie, passiva e golpe vão pelo id**, que não muda e não se confunde. Para achar o id, digite `!pals lendário` no jogo ou
procure em `pals.txt`, `passivas.txt` e `golpes.txt`, que trazem o id e os nomes em português e inglês. O guia, com todas as opções, está em
**[docs/criar-pals.md](docs/criar-pals.md)**.

## Como a entrega funciona

- **O Pal vai para o time; com o time cheio, para a caixa.** O aviso diz onde e, na caixa, em qual página.
- **Time e caixa cheios: o Pal espera.** Ele nem chega a ser criado. O jogador lê que precisa liberar uma vaga, e recebe quando liberar.
- **Quem está fora do jogo recebe quando entrar.** Quem está montado recebe quando desmontar.
- **Uma compra nunca vira dois Pals.** O número da compra fica gravado, mesmo depois de reiniciar.
- **Uma entrega por vez**, com uns 5 segundos cada, começando 20 segundos depois que a pessoa entra.
- **O módulo confere o Pal depois de entregar** e escreve de novo o que o jogo tiver trocado. Se algo não ficar, a entrega sai como `parcial`
  e diz o que faltou.
- **Na dúvida, não repete.** Se o servidor cair no meio de uma entrega, ela fica como `conferir`: veja se o Pal chegou e, se não, use
  `!palrepetir`.

Para o jogo, a pessoa **capturou** o Pal: conta na Paldeck e dá o XP de captura.

## Avisos

O jogador pode ser avisado no canto da tela, numa janela ou não ser avisado, e dá para anunciar a todos. O de cima vale mais:

1. **O pedido:** `calado` no comando, ou `"aviso"` e `"anuncio"` na API.
2. **O modelo:** `"aviso": "canto"`, `"janela"` ou `"nao"`, e `"anuncio": "tela"`, `"chat"` ou `"nao"`.
3. **Geral:** os mesmos nomes no `config.json`, onde também ficam os textos.

Os eventos `criador.entregue`, `criador.falhou` e `criador.cancelado` saem **mesmo com os avisos desligados**. Para levar ao Discord ou ao seu
site, use o [alado-avisos](https://github.com/grolandao/alado-avisos).

## Instalar

Precisa do **Palworld 1.1.1** com [alado-ue4ss](https://github.com/grolandao/alado-ue4ss),
[alado-core](https://github.com/grolandao/alado-core) e [alado-comandos](https://github.com/grolandao/alado-comandos), todos na 1.0.0.

1. Baixe o `AladoCriador-1.0.0.zip` da [página de Releases](https://github.com/grolandao/alado-criador/releases) e extraia.
2. Com o servidor **parado**, copie a pasta `AladoCriador` para `Pal/Binaries/Linux/ue4ss/Mods/`, ao lado da `AladoCore`.
3. Ponha o nome na lista do `AladoCore/modulos.json`, junto dos que você já tem. Se só tem o `AladoComandos`, fica assim:
   ```json
   { "pasta": "..", "modulos": ["AladoComandos", "AladoCriador"] }
   ```
4. Ligue o servidor. O `UE4SS.log` mostra `[alado] criador: 4 modelos prontos`.

```
AladoCriador/
  modelos/         os Pals prontos: um arquivo para cada
    _modelo.json   copie este para criar um novo
  pals.txt         os ids, com os nomes em português e inglês
  passivas.txt
  golpes.txt
  config.json      avisos, espera e os textos que o jogador vê
  dados/           criado pelo módulo: as entregas
```

Para atualizar, copie só o `modulo.so` e os três `.txt`: o resto é seu.

## Vender pela loja

A pessoa compra no site e o Pal chega sozinho, mesmo que ela só entre no jogo amanhã. O guia, com um exemplo pronto em PHP, está em
**[docs/loja.md](docs/loja.md)**.

| Ação | O que faz |
|---|---|
| `criador.entregar` | dá um Pal ao `jogador` (uid): um `modelo`, um `pal` montado na hora, ou o modelo com algo trocado |
| `criador.entrega` | como está uma entrega, pela `compra` ou pelo id dela |
| `criador.entregas` | as mais novas, de todos ou de um `jogador`, com filtro por `estado` |
| `criador.cancelar` | tira da fila, para estorno |
| `criador.repetir` | põe de novo na fila uma que falhou |
| `criador.modelos` | os modelos prontos: serve para mostrar no site |
| `criador.nomes` | as listas de `pals`, `passivas` ou `golpes`, com id, português e inglês |
| `criador.recarregar` | lê os arquivos de novo; devolve os problemas que achou |

As ações saem na [API do alado-core](https://github.com/grolandao/alado-core/blob/main/docs/api.md) e no Lua, e outros módulos também podem
chamar. Cada entrega fica gravada em `AladoCore/logs/registros/criador-<dia>.jsonl`.

## Compilar

Precisa de Docker e dos quatro repositórios lado a lado:

```bash
git clone https://github.com/grolandao/alado-ue4ss
git clone https://github.com/grolandao/alado-core
git clone https://github.com/grolandao/alado-comandos
git clone https://github.com/grolandao/alado-criador
cd alado-criador
scripts/compilar.sh                                                 # saida/AladoCriador/
scripts/testar.sh                                                   # os testes que não precisam do jogo
scripts/instalar.sh /caminho/do/PalServer saida/AladoCriador        # com o servidor parado
```

## O que foi testado

| | |
|---|---|
| A leitura dos modelos e do chat, as listas, a fila e o arquivo dela, os exemplos da documentação | testes automáticos (`scripts/testar.sh`) |
| O módulo com o alado-comandos compilado e um jogo simulado: comandos, avisos, compra repetida, jogador fora, montado, caixa cheia, falhas, reinício no meio, recarregar | testes automáticos |
| Criar o Pal, escrever e reler todos os valores | num servidor Palworld 1.1.1 real, sem jogador: as 287 espécies (normal e alfa), as 132 passivas e os 300 golpes |
| As ações pela API e o exemplo em PHP | num servidor 1.1.1 real |
| Três modelos prontos entregues por `!darpal`: `mascote`, `trabalhador` e `lutador` | com **um jogador** conectado, no mesmo servidor |
| Muitas entregas seguidas, muitas horas no ar | **ainda não testadas** |

## Licença

[MIT](LICENSE). Bibliotecas de terceiros em [CREDITOS.md](CREDITOS.md).

Projeto independente, sem relação com a Pocketpair, a Epic Games ou a Valve. Palworld é marca da Pocketpair, Inc.
