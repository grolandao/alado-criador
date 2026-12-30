# Criar e ajustar Pals

## Em 4 passos

1. Copie `AladoCriador/modelos/_modelo.json` com outro nome: `guerreiro.json` vira `!darpal Fulano guerreiro`. Só letras, números, `_` e `-`,
   sem espaço, e que não seja o nome de um Pal.
2. Escreva a espécie e o que quiser fixar. Apague as outras linhas.
3. No jogo, como admin, digite `!palrecarregar`. Se abrir uma janela, ela diz o que corrigir.
4. `!pals` mostra o novo na lista.

## Achar o id

Nos arquivos e na API, espécie, passiva e golpe vão **pelo id**, igual ao da lista, com as mesmas maiúsculas. O nome fica para a procura:

- no jogo, `!pals shadowbeak` mostra `Shadowbeak (BlackGriffon)`: o id é `BlackGriffon`;
- no computador, abra `pals.txt`, `passivas.txt` ou `golpes.txt` e use Ctrl+F. O id é a primeira coluna.

Escreveu errado? O erro sugere os ids mais parecidos.

## As opções do arquivo

| Opção | Valores | Se não puser |
|---|---|---|
| `especie` | id do `pals.txt` | é obrigatória |
| `nivel` | 1 a 80 | 1 |
| `estrelas` | 0 a 4, a condensação | 0 |
| `sexo` | `"Male"` ou `"Female"` | o jogo sorteia |
| `alfa` | `true` ou `false` | `false` |
| `raro` | `true` ou `false`: o lucky, que brilha | `false` |
| `desperto` | `true` ou `false` | `false` |
| `talentos` | `vida`, `ataque`, `defesa`, de 0 a 100: os IVs | o jogo sorteia |
| `almas` | `vida`, `ataque`, `defesa`, `trabalho`, de 0 a 30: as da estátua | 0 |
| `passivas` | até 4 ids do `passivas.txt`; `[]` = nenhuma | o jogo sorteia |
| `golpes` | até 3 ids do `golpes.txt` | os que o jogo escolher |
| `trabalho` | `{ "Mining": 8 }`, de 1 a 10 | o da espécie |
| `trabalho_todos` | 1 a 10, para todos os que ela faz | o da espécie |
| `apelido` | até 24 letras | sem apelido |
| `descricao` | o que o `!pals` mostra | a espécie, o nível e as estrelas |
| `aviso` | `"canto"`, `"janela"` ou `"nao"` | o do `config.json` |
| `anuncio` | `"tela"`, `"chat"` ou `"nao"` | o do `config.json` |
| `ativo` | `false` = desligado | `true` |

### Os trabalhos

`EmitFlame` fogo · `Watering` regar · `Seeding` plantar · `GenerateElectricity` eletricidade · `Handcraft` artesanato · `Collection` coleta ·
`Deforest` madeira · `Mining` mineração · `OilExtraction` petróleo · `ProductMedicine` remédios · `Cool` resfriamento · `Transport` transporte ·
`MonsterFarm` fazenda

### O que o jogo não deixa

- **Trabalho que a espécie não faz.** Um Lamball não minera. A última coluna do `pals.txt` diz quais cada um faz.
- **Golpe exclusivo de outra espécie.** A última coluna do `golpes.txt` diz em quem cada golpe serve; `todos` são os que têm fruta de
  habilidade.
- **Alfa e lucky juntos** são aceitos, mas o jogo só mostra o lucky.

## Na prática

**`minerador.json`**: Pal de base.
```json
{
  "descricao": "Astegon minerador",
  "especie": "BlackMetalDragon",
  "nivel": 50,
  "estrelas": 4,
  "almas": { "trabalho": 20 },
  "passivas": ["CraftSpeed_up3", "CraftSpeed_up2"],
  "trabalho": { "Mining": 10 }
}
```

**`premio.json`**: prêmio de evento, com janela para quem ganhou e anúncio para todos.
```json
{
  "descricao": "Prêmio do evento",
  "especie": "JetDragon",
  "nivel": 60,
  "raro": true,
  "apelido": "Campeão",
  "aviso": "janela",
  "anuncio": "tela"
}
```

**`surpresa.json`**: só a espécie e o nível. Cada um que recebe ganha IVs, passivas e sexo diferentes.
```json
{
  "especie": "Kitsunebi",
  "nivel": 10
}
```

## Pelo chat

`!darpal <jogador> <modelo ou Pal> [opções]`. Aqui valem os nomes em português e inglês, com ou sem acento. As vírgulas são opcionais, e a ordem
também. Num modelo, o que você escrever troca só aquela parte.

| Escreva | |
|---|---|
| `nv 60` ou só `60` | nível |
| `4 estrelas` | estrelas |
| `alfa`, `lucky`, `desperto` | |
| `macho`, `fêmea` | |
| `iv 100` ou `iv 100/90/80` | talentos: todos, ou vida/ataque/defesa |
| `almas 10` ou `almas 10/10/10/5` | almas: todas, ou vida/ataque/defesa/trabalho |
| `passivas Lendário + Dedicado` | até 4, com `+` ou vírgula |
| `golpes Apocalipse, Lança de Rocha` | até 3 |
| `trabalho 8` | todos os que a espécie faz |
| `apelido Rei do Gelo` | até a vírgula ou o fim |
| `calado` | não avisa o jogador nem anuncia |

Exemplo: `!darpal Fulano Anubis nv 60, alfa, iv 100, passivas Lendário + Dedicado, apelido Faraó`

## O config.json

| Opção | Padrão | O que faz |
|---|---|---|
| `aviso` | `"canto"` | como avisar quem recebeu: `"canto"`, `"janela"` ou `"nao"` |
| `anuncio` | `"nao"` | contar a todos: `"tela"`, `"chat"` ou `"nao"` |
| `avisar_espera` | `true` | dizer ao jogador que falta desmontar ou liberar a caixa |
| `esperar_offline` | `true` | `false` recusa o pedido de quem está fora do jogo |
| `espera` | `"20s"` | quanto esperar depois que a pessoa entra, morre ou se teleporta: `"5s"` a `"10min"` |
| `tentativas` | `3` | quantas vezes tentar, se o jogo não entregar |
| `historico` | `"90d"` | por quanto tempo lembrar das entregas feitas: `"1d"` a `"3650d"`, ou `"sempre"` |
| `textos` | | o que os jogadores leem |

Os tempos são o número colado na unidade: `s`, `min`, `h` ou `d`, como `"20s"`, `"10min"` ou `"1d 12h"`.

Para outro grupo poder usar os comandos, o `config.json` do **alado-comandos** aceita: `"darpal": { "quem": "moderador" }`.

## Se der errado

Modelo com erro fica de fora e os outros continuam. O motivo aparece na janela do `!palrecarregar` e no `UE4SS.log`:

| Aviso | Faça |
|---|---|
| `não existe a espécie "Foxparks"; parecidos: "Kitsunebi" (Foxparks)` | use o id, que está entre aspas na sugestão |
| `"iv" não existe; as chaves são: ...` | use uma das chaves da lista |
| `o golpe "..." não serve em ...` | escolha outro: a última coluna do `golpes.txt` diz em quem ele serve |
| `... não faz o trabalho ...` | escolha um dos que o aviso mostra |
| `"espera" é um tempo ...` | escreva como `"20s"`: sem espaço entre o número e a unidade |
| `erro perto da linha N` | quase sempre falta uma vírgula no fim da linha de cima, ou uma aspa |
| `config.json: ... Nada mudou` | o `config.json` está com defeito: corrija antes de reiniciar, porque sem ele o módulo não liga |

Saiu um Pal novo numa atualização do jogo? Acrescente a linha dele no `pals.txt` e digite `!palrecarregar`.
