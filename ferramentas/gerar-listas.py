#!/usr/bin/env python3
"""Gera pals.txt, passivas.txt e golpes.txt a partir das tabelas do jogo. Rode a cada versão nova do Palworld.

1. Extraia as tabelas do pak do servidor, com o repak (https://github.com/trumank/repak):
     repak unpack -o tabelas -i 'Pal/Content/Pal/DataTable/Character/DT_PalMonsterParameter*' \\
       -i 'Pal/Content/Pal/DataTable/PassiveSkill/DT_PassiveSkill_Main*' -i 'Pal/Content/Pal/DataTable/Waza/*' \\
       -i 'Pal/Content/L10N/pt-BR/Pal/DataTable/Text/*' -i 'Pal/Content/L10N/en/Pal/DataTable/Text/*' \\
       PalServer/Pal/Content/Paks/Pal-LinuxServer.pak
2. ferramentas/gerar-listas.py tabelas ../alado-core/AladoCore/tabelas/itens.json 1.1.1

O itens.json do alado-core diz quais golpes têm fruta de habilidade: esses qualquer Pal aprende.
"""
import collections
import json
import os
import struct
import sys

sys.dont_write_bytecode = True
from uasset import Package, read_datatable  # noqa: E402

if len(sys.argv) != 4:
    sys.exit(__doc__)
TABELAS, ITENS, VERSAO = sys.argv[1:]
DESTINO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "AladoCriador")
EQUIPAMENTO = ("AddShotWeapon", "AddMeleeWeapon", "AddArmor", "AddAccessory")
DE_PAL = ("AddPal", "AddRarePal", "AddWorldTreePal", "AddMutationPal")
# Ainda inacabado no jogo: sem sela e sem habilidades
FORA = {"WorldTreeDragon"}
# Os nomes do jogo (EPalWorkSuitability), os mesmos do TRABALHOS em src/pal.cpp
TRABALHOS = ("EmitFlame", "Watering", "Seeding", "GenerateElectricity", "Handcraft", "Collection", "Deforest", "Mining", "OilExtraction",
             "ProductMedicine", "Cool", "Transport", "MonsterFarm")


def abrir(caminho):
    p = os.path.join(TABELAS, "Pal/Content", caminho)
    return Package(p + ".uasset", p + ".uexp")


def tabela(caminho):
    return {n: {k: v["value"] for k, v in linha.items()} for n, linha in read_datatable(abrir("Pal/DataTable/" + caminho))[0]}


def fstring(b, p):
    (n,) = struct.unpack_from("<i", b, p)
    p += 4
    if n < 0:
        return b[p:p - 2 * n].decode("utf-16-le").rstrip("\0"), p - 2 * n
    return b[p:p + max(n - 1, 0)].decode("utf-8"), p + n


def textos(lingua, nome):
    """O FText de cada linha: histórico 0 = espaço de nomes, chave e texto; -1 = texto sem tradução."""
    pk, r = abrir(f"L10N/{lingua}/Pal/DataTable/Text/{nome}"), {}
    for linha, campos in read_datatable(pk)[0]:
        b, p = pk.uexp, campos["TextData"]["off"]
        historico = struct.unpack_from("<b", b, p + 4)[0]
        p += 5
        t = ""
        if historico == 0:
            p = fstring(b, fstring(b, p)[1])[1]
            t = fstring(b, p)[0]
        elif historico == -1 and struct.unpack_from("<i", b, p)[0]:
            t = fstring(b, p + 4)[0]
        t = " ".join(t.replace("|", "/").split())
        if len(t) > 1 and not t.endswith("_Text"):
            r[linha] = t
    return r


def gravar(arquivo, cabecalho, linhas, colunas):
    larguras = [max(len(x[i]) for x in linhas) for i in range(colunas - 1)]
    with open(os.path.join(DESTINO, arquivo), "w", encoding="utf-8") as f:
        f.write("\n".join("# " + x if x else "#" for x in cabecalho.strip().split("\n")) + "\n\n")
        for x in linhas:
            f.write(" | ".join([c.ljust(n) for c, n in zip(x, larguras)] + [x[colunas - 1]]) + "\n")
    print(f"{arquivo}: {len(linhas)}")


def ordem(x):
    import unicodedata
    return unicodedata.normalize("NFD", x[1].lower()).encode("ascii", "ignore"), x[0]


# --- Espécies: as da Paldeck que têm a versão alfa. As outras são cópias de missão, torre, plataforma de petróleo e invocação
bichos = tabela("Character/DT_PalMonsterParameter")
pt, en = (textos(x, "DT_PalNameText_Common") for x in ("pt-BR", "en"))
existe = {k.lower() for k in bichos}
pals = []
for k, v in bichos.items():
    chave = v["OverrideNameTextID"] if v["OverrideNameTextID"] != "None" else f"PAL_NAME_{k}"
    if v["IsPal"] and v["ZukanIndex"] > 0 and "boss_" + k.lower() in existe and not v["IsUncapturable"] and chave in pt and k not in FORA:
        faz = [f"{t} {v['WorkSuitability_' + t]}" for t in TRABALHOS if v["WorkSuitability_" + t] > 0]
        pals.append([k, pt[chave], en.get(chave, pt[chave]), ", ".join(faz) or "nenhum"])
for lado in (1, 2):  # nome repetido leva o id, menos no Pal original (o de id mais curto)
    grupos = collections.defaultdict(list)
    for x in pals:
        grupos[x[lado].lower()].append(x)
    for g in grupos.values():
        for x in sorted(g, key=lambda x: len(x[0]))[1:]:
            x[lado] += f" ({x[0]})"
gravar("pals.txt", f"""pals.txt: os {len(pals)} Pals que dá para entregar. Palworld {VERSAO}

Para achar um: abra num editor de texto e use a busca (Ctrl+F). No jogo: !pals anubis
Nos arquivos e na API vai o id, a primeira coluna: "especie": "Anubis". No chat vale também o nome em português ou inglês.
O alfa não está aqui: escreva a espécie e peça "alfa": true.

A última coluna são os trabalhos na base e o nível de cada um: só esses podem ser melhorados.
  EmitFlame fogo, Watering regar, Seeding plantar, GenerateElectricity eletricidade, Handcraft artesanato, Collection coleta,
  Deforest madeira, Mining mineração, OilExtraction petróleo, ProductMedicine remédios, Cool resfriamento, Transport transporte,
  MonsterFarm fazenda

O módulo lê esta lista. Saiu um Pal novo? Acrescente a linha dele e use !palrecarregar.

id | português | inglês | trabalhos""", sorted(pals, key=ordem), 4)

# --- Passivas: as que o jogo mostra e que são de Pal, não só de equipamento
pt, en = (textos(x, "DT_SkillNameText_Common") for x in ("pt-BR", "en"))
passivas = []
for k, v in tabela("PassiveSkill/DT_PassiveSkill_Main").items():
    chave = v["OverrideNameTextId"] if v["OverrideNameTextId"] != "None" else f"PASSIVE_{k}"
    if v["Category"] != "EPalPassiveCategory::SortDisplayable" or chave not in pt:
        continue
    if any(v[a] for a in EQUIPAMENTO) and not any(v[a] for a in DE_PAL):
        continue
    passivas.append((k, pt[chave], en.get(chave, pt[chave]), str(v["Rank"])))
gravar("passivas.txt", f"""passivas.txt: as {len(passivas)} habilidades passivas de Pal. Palworld {VERSAO}

Um Pal tem até 4. Nos arquivos e na API vai o id, a primeira coluna: "passivas": ["Legend"]. No chat vale também o nome.
O nível é o do jogo: de -3 (ruim) a 6; quanto maior, melhor.

id | português | inglês | nível""", sorted(passivas, key=lambda x: (-int(x[3]), ordem(x))), 4)

# --- Golpes: os que têm fruta servem em qualquer Pal; os outros, só em quem aprende subindo de nível
frutas = {k[len("SkillCard_"):].lower() for k in json.load(open(ITENS, encoding="utf-8")) if k.startswith("SkillCard_")}
validos, quem = {x[0] for x in pals}, collections.defaultdict(set)
for v in tabela("Waza/DT_WazaMasterLevel").values():
    if v["PalID"] in validos:
        quem[v["WazaID"].split("::")[1]].add(v["PalID"])
golpes = {}
for v in tabela("Waza/DT_WazaDataTable").values():
    k, chave = v["WazaType"].split("::")[1], "ACTION_SKILL_" + v["WazaType"].split("::")[1]
    if v["DisabledData"] or chave not in pt or chave not in en:
        continue
    if k.lower() in frutas or quem[k]:
        golpes[k] = (k, pt[chave], en[chave], "todos" if k.lower() in frutas else ", ".join(sorted(quem[k])))
gravar("golpes.txt", f"""golpes.txt: os {len(golpes)} golpes que dá para escolher. Palworld {VERSAO}

Um Pal leva até 3. Nos arquivos e na API vai o id, a primeira coluna: "golpes": ["Apocalypse"]. No chat vale também o nome.
A última coluna diz quem pode usar: "todos" são os que têm fruta de habilidade; os outros, só as espécies escritas ali.

id | português | inglês | quem pode""", sorted(golpes.values(), key=lambda x: (x[3] != "todos", ordem(x))), 4)
