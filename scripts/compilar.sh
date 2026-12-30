#!/usr/bin/env bash
# compilar.sh: compila o módulo em saida/AladoCriador/, pronto para copiar para Mods/. Precisa de Docker e dos repositórios
# alado-core e alado-ue4ss clonados ao lado deste (ou ALADO_CORE=/caminho e ALADO_UE4SS=/caminho).
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
CORE="${ALADO_CORE:-$RAIZ/../alado-core}"
[[ -x "$CORE/scripts/compilar-modulo.sh" ]] || { echo "ERRO: não achei o alado-core em $CORE. Clone ao lado deste ou use ALADO_CORE="; exit 1; }
"$CORE/scripts/compilar-modulo.sh" "$RAIZ/AladoCriador"
rm -rf "$RAIZ/saida/AladoCriador/modelos"
cp -r "$RAIZ"/AladoCriador/{modelos,pals.txt,passivas.txt,golpes.txt,LEIA.txt} "$RAIZ"/LICENSE "$RAIZ"/CREDITOS.md "$RAIZ/saida/AladoCriador/"
