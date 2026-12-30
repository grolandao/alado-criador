// Texto: comparar sem ligar para maiúscula e acento, e ler JSON escrito à mão.
#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace criador
{
    // "Horário" -> "horario". Só as letras latinas com acento; o resto fica como está
    std::string simples(const std::string& utf8);
    std::string aparar(const std::string& s);
    bool ler_tempo(const std::string& escrito, int64_t& segundos); // só s, min, h e d, colados no número: "20s", "24h", "1d 12h"

    // JSON como gente escreve: aceita comentário, vírgula sobrando e BOM. Devolve o erro, com a linha, ou vazio
    std::string ler_json(const std::string& conteudo, nlohmann::json& j);
}
