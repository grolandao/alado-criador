#include "texto.hpp"

#include <algorithm>
#include <sstream>

namespace criador
{
    using Json = nlohmann::json;

    std::string simples(const std::string& s)
    {
        // U+00C0 a U+00FF, em ordem. '\0' = não é letra que se troque
        static const char* latim = "aaaaaaaceeeeiiiidnooooo\0ouuuuy\0saaaaaaaceeeeiiiidnooooo\0ouuuuy\0y";
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
        {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if (c >= 'A' && c <= 'Z') r += static_cast<char>(c + 32);
            else if (c == 0xC3 && i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80)
            {
                const char letra = latim[static_cast<unsigned char>(s[i + 1]) - 0x80];
                if (letra) r += letra;
                else r += s[i], r += s[i + 1];
                ++i;
            }
            else r += s[i];
        }
        return r;
    }

    std::string aparar(const std::string& s)
    {
        const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? "" : s.substr(a, b - a + 1);
    }

    bool ler_tempo(const std::string& escrito, int64_t& total)
    {
        total = 0;
        std::istringstream partes(escrito);
        std::string p, certo;
        while (partes >> p)
        {
            size_t i = 0;
            int64_t n = 0;
            for (; i < p.size() && i < 7 && p[i] >= '0' && p[i] <= '9'; ++i) n = n * 10 + (p[i] - '0');
            const std::string u = p.substr(i);
            const int64_t vale = u == "s" ? 1 : u == "min" ? 60 : u == "h" ? 3600 : u == "d" ? 86400 : 0;
            if (!i || !vale) return false;
            total += n * vale;
            certo += (certo.empty() ? "" : " ") + p;
        }
        return total > 0 && certo == escrito; // sem espaço sobrando nem quebra de linha
    }

    namespace
    {
        // Tira a vírgula que sobra antes de } ou ]. Vira espaço, para as posições dos erros não mudarem
        std::string sem_virgula_sobrando(std::string s)
        {
            size_t virgula = std::string::npos;
            for (size_t i = 0; i < s.size(); ++i)
            {
                const char c = s[i];
                if (c == '"')
                {
                    for (++i; i < s.size() && s[i] != '"'; ++i)
                        if (s[i] == '\\') ++i;
                    virgula = std::string::npos;
                }
                else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') i = std::min(s.find('\n', i), s.size());
                else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*')
                {
                    const size_t f = s.find("*/", i + 2);
                    i = f == std::string::npos ? s.size() : f + 1;
                }
                else if (c == ',') virgula = i;
                else if (c == '}' || c == ']')
                {
                    if (virgula != std::string::npos) s[virgula] = ' ';
                    virgula = std::string::npos;
                }
                else if (static_cast<unsigned char>(c) > 32) virgula = std::string::npos;
            }
            return s;
        }
    }

    std::string ler_json(const std::string& conteudo, Json& j)
    {
        const std::string s = sem_virgula_sobrando(conteudo);
        try
        {
            j = Json::parse(s, nullptr, true, true);
            return j.is_object() ? "" : "o arquivo tem de começar com { e terminar com }";
        }
        catch (const Json::parse_error& e)
        {
            if (aparar(s).empty()) return "o arquivo está vazio";
            if (std::string(e.what()).find("UTF-8") != std::string::npos) return "salve o arquivo em UTF-8 (no Bloco de Notas: Salvar como, Codificação)";
            const size_t ate = std::min(e.byte ? e.byte - 1 : 0, s.size());
            // Se o erro está no começo de uma linha, a vírgula que falta é da linha de cima
            const auto linha = std::count(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(ate), '\n') + 1;
            return "erro perto da linha " + std::to_string(linha) + ": confira se falta uma vírgula no fim da linha anterior, uma aspa ou uma chave";
        }
    }
}
