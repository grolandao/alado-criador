// O Pal pedido: o que cada campo aceita e o que se digita no chat. Sem o jogo e sem o core.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "listas.hpp"

namespace criador
{
    using Json = nlohmann::json;

    // Os limites do próprio jogo
    constexpr int NIVEL_MAX = 80, ESTRELAS_MAX = 4, ALMA_MAX = 30, TALENTO_MAX = 100, TRABALHO_MAX = 10;
    constexpr size_t PASSIVAS_MAX = 4, GOLPES_MAX = 3, APELIDO_MAX = 24;

    // -1 em talento, 0 em sexo e false em tem_* = não pedido: fica o que o jogo sortear
    struct Pal
    {
        std::string especie;                   // sem BOSS_
        int nivel = 1, estrelas = 0, sexo = 0; // sexo: 1 macho, 2 fêmea, como em EPalGenderType
        bool alfa = false, raro = false, desperto = false;
        int t_vida = -1, t_ataque = -1, t_defesa = -1;
        int a_vida = 0, a_ataque = 0, a_defesa = 0, a_trabalho = 0;
        bool tem_passivas = false;
        std::vector<std::string> passivas, golpes;
        int trabalho_todos = 0;                     // todos os trabalhos que a espécie já faz sobem até este nível
        std::vector<std::pair<int, int>> trabalhos; // trabalho (EPalWorkSuitability), nível
        std::string apelido;
        std::string id_no_jogo() const { return (alfa ? "BOSS_" : "") + especie; }
    };

    // Um campo que veio em "por_cima" troca o de "base". null = tirar o campo
    Json juntar(Json base, const Json& por_cima);
    // Chaves fixas e só ids: é o que vale nos arquivos e na API. Devolve o erro, ou vazio
    std::string ler_pal(const Json& j, const Listas& l, Pal& p);

    // "Anubis nv 60, 4 estrelas, alfa, passivas Lendário + Sério": aqui valem os nomes, e sai o mesmo JSON, com ids.
    // O começo é um modelo ou uma espécie. modelos: nome -> espécie
    struct Digitado { std::string modelo; Json pal = Json::object(); bool calado = false; };
    std::string ler_digitado(const std::string& texto, const std::map<std::string, std::string>& modelos, const Listas& l, Digitado& d);

    std::string nome_do_trabalho(int qual);               // 8 -> Mining
    std::string descrever(const Pal& p, const Listas& l); // Anubis alfa, nível 60, 4 estrelas
}
