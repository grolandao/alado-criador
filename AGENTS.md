# AGENTS.md — alado-criador

Machine-oriented context for coding agents. Human docs are in Portuguese. When this file and a source file disagree, the source file
wins: report the mismatch.

## 0. FACTS

```yaml
what: alado-core module (C++ .so) that builds a Pal to order and gives it to a player
runs_on: {palworld: 1.1.1, alado_ue4ss: 1.0.0, alado_core: 1.0.0, alado_comandos: 1.0.0, contract: 1}
module_name: criador
requires: comandos
installed_at: Pal/Binaries/Linux/ue4ss/Mods/AladoCriador/   # listed in AladoCore/modulos.json, not in mods.txt
reads: [config.json, pals.txt, passivas.txt, golpes.txt, modelos/*.json]   # start and !palrecarregar; names starting with _ are ignored
writes: dados/entregas.json    # the queue and the history; ids are p1, p2, ...
uses_unreal_api: true          # only src/jogo.cpp
actions: [criador.entregar, criador.entrega, criador.entregas, criador.cancelar, criador.repetir, criador.modelos, criador.nomes, criador.recarregar]
internal_actions: [criador.montar, criador.abrir]   # api: false, used by the chat commands
events: [criador.entregue, criador.falhou, criador.cancelado]   # same payload in the "criador" record
core_actions_used: [jogador.ver, jogador.time, jogador.caixa, mensagem.avisar, mensagem.janela, mensagem.anunciar]
states: [fila, criando, entregue, parcial, falhou, conferir, cancelada]
```

## 1. HARD RULES

1. Files and the API take fixed keys and ids only (`ler_pal`, exact match). Names in Portuguese or English are accepted only in chat
   (`ler_digitado`), which outputs the same JSON with ids. A wrong id gets the closest ids in the error.
2. A Pal may have been paid for. Write `criando` to disk before touching the game; after a restart that state becomes `conferir` and is never
   retried automatically. Same `compra` returns the existing delivery; same `compra` with another request is 409.
3. Never create the Pal if there is no free slot in the party or in the box. Check right before creating.
4. Everything that touches game objects stays in `src/jogo.cpp`: fields and functions are resolved by name at start. If one is missing, the
   module refuses deliveries (503 `jogo_mudou`) instead of guessing.
5. Never keep a raw object pointer between ticks without checking it again (`Punho` holds the object and the Pal's InstanceId).
6. Remove only a Pal this module created and that has no owner.
7. In-game notices: the request wins over the template, which wins over `config.json`. Events are emitted even when notices are off.
8. People who are not programmers write the files. Every error must say the file, the problem and what to do, in Portuguese.
9. Do not test on a live server. No IPs, passwords, tokens or player uids in the repository. No AI attribution anywhere. Commit/push only
   when asked. Say what was not tested with a connected player.

## 2. MAP

| Path | Contents |
|---|---|
| `AladoCriador/src/pal.*` | the Pal: keys, limits, strict JSON reading, chat parsing. No core, no game |
| `AladoCriador/src/listas.*` | the .txt lists: lookup by id or name, search, closest matches |
| `AladoCriador/src/livro.*` | deliveries: queue, purchases, history, atomic save |
| `AladoCriador/src/texto.*` | accent/case folding, durations, lenient JSON |
| `AladoCriador/src/jogo.*` | the only file with the Unreal API: spawn, write, verify, capture, remove |
| `AladoCriador/src/main.cpp` | actions, chat commands, the delivery steps (one per second), messages |
| `ferramentas/gerar-listas.py` | builds the .txt lists from extracted game tables and the core's `itens.json` |
| `testes/puro.cpp` | lists, both readers, the book, and every example in the docs |
| `testes/modulo.cpp` | the built AladoComandos and this module with `testes/jogo_falso.cpp` in place of `jogo.cpp`, in a fake core with a fake clock |
| `exemplos/loja.php` | PHP shop client; not in the Release |

## 3. TASKS

| Task | Do |
|---|---|
| Build | `scripts/compilar.sh` (needs `../alado-core`, `../alado-ue4ss` and Docker) |
| Test | `scripts/testar.sh` (also needs `../alado-comandos`). It does not cover `jogo.cpp`: that needs a real server |
| New field for the Pal | `CAMPOS` and `ler_pal` in `pal.cpp`, `aplicar` and `conferir` in `jogo.cpp`, `_modelo.json`, `docs/criar-pals.md`, a test |
| New message | `TEXTOS` in `main.cpp`, `config.json`, a test |
| Game update | extract the tables, run `ferramentas/gerar-listas.py <tables> <itens.json> <version>`, then a real server |

## 4. PITFALLS

- How it works: `SpawnNPCForServer` creates a wild Pal beside the player, the values are written to its save parameter, then
  `PalCaptureSuccess` hands it over. For the game this is a capture: Paldeck and capture XP count.
- The game rebuilds the moves during the capture, so moves are written only afterwards, checked one second later and written again if needed.
- The Pal appears in the world a moment after the spawn call. Until then there is nothing to write to.
- Alpha is another CharacterID (`BOSS_` + species). Lucky is a flag on the normal one.
- `GetRank` returns stars + 1.
- Work levels are stored as a bonus over the species' own. A work the species does not have cannot be added: the last column of `pals.txt`.
- Two moves of different species may share a name; the chat reader picks the one that fits the Pal.
- The core parses `config.json` before the module starts and is stricter than `ler_json`: a trailing comma there keeps the module off. That
  is why `!palrecarregar` refuses it too. Files in `modelos/` may have one.
- Do not send the API's own `id` when polling is expected: it replays the first answer (`fila`). `compra` returns the current state.
