# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [1.0.0] - 2026-12-30

Primeira versão, para o **Palworld 1.1.1** com o `alado-ue4ss`, o `alado-core` e o `alado-comandos` 1.0.0.

- Um arquivo por Pal na pasta `modelos/`, com modelo comentado e quatro prontos; `!palrecarregar` lê tudo sem reiniciar.
- Espécie, nível, estrelas, sexo, alfa, lucky, desperto, talentos, almas, passivas, golpes, nível de trabalho e apelido.
- `!darpal` dá um modelo, um modelo com algo trocado ou um Pal montado na hora, com os nomes em português ou inglês.
- `!pals`, `!palcancelar`, `!palrepetir` e `!palrecarregar`.
- Listas com id, português e inglês: 287 Pals, 132 passivas e 300 golpes.
- Fila que continua depois de reiniciar e espera quem está fora, montado ou com a caixa cheia.
- Avisos configuráveis no geral, no modelo e no pedido, com texto editável.
- Ações `criador.entregar`, `criador.entrega`, `criador.entregas`, `criador.cancelar`, `criador.repetir`, `criador.modelos`, `criador.nomes` e
  `criador.recarregar`; os eventos `criador.entregue`, `criador.falhou` e `criador.cancelado`; e um exemplo de loja em PHP. A mesma compra
  nunca entrega duas vezes.
