# Vender Pals pela loja

A pessoa compra no site, a loja chama a API e o Pal chega sozinho. Se ela estiver fora do jogo, recebe quando entrar.

## 1. Ligar a API

No `AladoCore/config.json`, crie um usuário que **só entrega Pals**, e reinicie o servidor:

```json
"api": {
  "ligada": true,
  "usuarios": [
    { "usuario": "loja", "senha": "uma senha longa", "permissoes": ["criador.entregar", "criador.entrega", "criador.cancelar"] }
  ]
}
```

De fábrica ela só atende na própria máquina. Se o site fica em outra, **não abra a porta**: veja a
[segurança da API](https://github.com/grolandao/alado-core/blob/main/docs/api.md#segurança).

## 2. Chamar

O exemplo em PHP está pronto em [`exemplos/loja.php`](../exemplos/loja.php), sem dependências:

```php
require 'loja.php';

// um modelo da pasta modelos/
$r = entregarPal('compra-1234', $uid, ['modelo' => 'trabalhador', 'de' => 'Loja']);

// o modelo com algo trocado: a pessoa escolheu o apelido no site
$r = entregarPal('compra-1235', $uid, ['modelo' => 'trabalhador', 'pal' => ['apelido' => 'Faraó']]);

// montado na hora
$r = entregarPal('compra-1236', $uid, ['pal' => ['especie' => 'Anubis', 'nivel' => 60, 'passivas' => ['Legend']]]);
```

| Campo | | Se não mandar |
|---|---|---|
| `jogador` | o uid | é obrigatório |
| `modelo` | o nome do arquivo | precisa do `pal` |
| `pal` | as [opções do Pal](criar-pals.md#as-opções-do-arquivo), com ids. Junto do `modelo`, troca só o que você mandar | o modelo como está |
| `compra` | o número da compra, até 100 letras | a entrega pode se repetir |
| `de` | quem deu, para a mensagem: "Loja te deu..." | "Você recebeu..." |
| `aviso` | `"canto"`, `"janela"` ou `"nao"` | o do modelo, ou o do `config.json` |
| `anuncio` | `"tela"`, `"chat"` ou `"nao"` | o do modelo, ou o do `config.json` |
| `esperar_offline` | `false` recusa quem está fora do jogo | o do `config.json` |

**Use sempre o uid**, e não o nome do jogador: o nome pode ter espaço, se repetir e mudar. A pessoa vê o dela com `!uid`.

Para testar no terminal:

```bash
ALADO_USUARIO=loja ALADO_SENHA='uma senha longa' php exemplos/loja.php compra-1234 <uid> trabalhador
```

Em outra linguagem é um `POST`, com o token do login:

```bash
curl -s -H "Authorization: Bearer $TOKEN" http://127.0.0.1:8213/v1/acoes/criador.entregar \
     -d '{"dados":{"jogador":"<uid>","modelo":"trabalhador","compra":"compra-1234"}}'
```

## 3. Saber se chegou

A resposta de `criador.entregar` quase sempre é `fila`: o jogo leva alguns segundos para criar o Pal, e a pessoa pode estar fora. O pedido já
está gravado no servidor. Para saber como ficou, pergunte pela compra, de minuto em minuto, ou escute os
[eventos](https://github.com/grolandao/alado-core/blob/main/docs/api.md#eventos) `criador.entregue` e `criador.falhou`:

```php
$r = verPal('compra-1234');
```

| `estado` | O que houve | Na loja |
|---|---|---|
| `fila` | esperando. `motivo` diz o quê: fora do jogo, montado, caixa cheia | nada: chega sozinho |
| `criando` | sendo entregue agora | nada |
| `entregue` | chegou. `onde` é `time` ou `caixa`, com `vaga` e `pagina` | feche o pedido |
| `parcial` | chegou, mas algo não ficou como pedido: veja `faltou` | avise um admin |
| `falhou` | o jogo não entregou, e o Pal **não** chegou | avise um admin, que pode usar `!palrepetir` |
| `conferir` | o servidor caiu no meio: pode ter chegado ou não | avise um admin, para olhar antes de repetir |
| `cancelada` | saiu da fila antes de chegar | |

O exemplo em PHP devolve ainda `tentar_depois`, quando o servidor está fora do ar: chame de novo com o **mesmo** número da compra.

**O número da compra nunca entrega duas vezes**, nem depois de reiniciar, por 90 dias (`historico` no `config.json`). Se ele voltar com um pedido
diferente, a resposta é 409 `compra_repetida`.

## Estorno

```php
cancelarPal('compra-1234'); // só enquanto está na fila
```

Depois de entregue, o Pal é do jogador, e o módulo não tira.

## Pelo Lua ou por outro módulo

A ação é a mesma: chame `criador.entregar` com os mesmos campos. Veja no alado-core o [Lua](https://github.com/grolandao/alado-core#lua) e o
[guia de módulos](https://github.com/grolandao/alado-core/blob/main/docs/criar-modulo.md).
