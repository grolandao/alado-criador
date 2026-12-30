#include "pal.hpp"

#include <algorithm>
#include <set>

#include "texto.hpp"

namespace criador
{
    namespace
    {
        const std::vector<std::string> CAMPOS = {"especie", "nivel", "estrelas", "sexo", "alfa", "raro", "desperto", "talentos", "almas", "passivas", "golpes", "trabalho", "trabalho_todos", "apelido"};
        // EPalWorkSuitability, de 1 a 13
        const std::vector<std::string> TRABALHOS = {"EmitFlame", "Watering", "Seeding", "GenerateElectricity", "Handcraft", "Collection", "Deforest", "Mining", "OilExtraction", "ProductMedicine", "Cool", "Transport", "MonsterFarm"};

        std::string em_lista(const std::vector<std::string>& v)
        {
            std::string r;
            for (const auto& x : v) r += (r.empty() ? "" : ", ") + x;
            return r;
        }
        size_t letras(const std::string& s) { return static_cast<size_t>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; })); }

        std::string inteiro(const Json& v, const std::string& nome, int min, int max, int& onde)
        {
            if (!v.is_number_integer() || v.get<int64_t>() < min || v.get<int64_t>() > max) return "\"" + nome + "\" é um número inteiro de " + std::to_string(min) + " a " + std::to_string(max);
            onde = v;
            return {};
        }

        std::string grupo(const Json& v, const std::string& nome, int max, const std::vector<std::pair<std::string, int*>>& campos)
        {
            std::vector<std::string> quais;
            for (const auto& c : campos) quais.push_back(c.first);
            if (!v.is_object()) return "\"" + nome + "\" é um grupo assim: { \"vida\": " + std::to_string(max) + " }. As chaves são: " + em_lista(quais);
            for (const auto& [k, x] : v.items())
            {
                const auto c = std::find_if(campos.begin(), campos.end(), [k = k](const auto& y) { return k == y.first; });
                if (c == campos.end()) return "em \"" + nome + "\" não existe \"" + k.substr(0, 40) + "\"; as chaves são: " + em_lista(quais);
                if (const std::string e = inteiro(x, nome + "." + k, 0, max, *c->second); !e.empty()) return e;
            }
            return {};
        }

        std::string lista_de_ids(const Json& v, const std::string& nome, size_t max, std::vector<std::string>& r)
        {
            const std::string erro = "\"" + nome + "\" é uma lista de até " + std::to_string(max) + " ids, assim: [\"um\", \"outro\"]";
            if (!v.is_array() || v.size() > max) return erro;
            for (const Json& x : v)
            {
                if (!x.is_string()) return erro;
                r.push_back(x);
            }
            return {};
        }
    }

    Json juntar(Json base, const Json& por_cima)
    {
        for (const auto& [k, v] : por_cima.items())
            if (v.is_null()) base.erase(k);
            else base[k] = v;
        return base;
    }

    std::string ler_pal(const Json& j, const Listas& l, Pal& p)
    {
        p = {};
        if (!j.is_object()) return "o Pal tem de ser um objeto { }";
        for (const auto& [k, v] : j.items())
            if (std::find(CAMPOS.begin(), CAMPOS.end(), k) == CAMPOS.end()) return "\"" + k.substr(0, 40) + "\" não existe; as chaves são: " + em_lista(CAMPOS);
        const std::string escrita = j.contains("especie") && j["especie"].is_string() ? j["especie"].get<std::string>() : "";
        if (escrita.empty()) return "falta a \"especie\": o id de um Pal, da primeira coluna do pals.txt";
        const Linha* e = l.pals.por_id(escrita);
        if (!e && chave(escrita).rfind("boss_", 0) == 0 && l.pals.achar(escrita.substr(5))) return "o alfa se pede assim: \"especie\": \"" + l.pals.achar(escrita.substr(5))->id + "\", \"alfa\": true";
        if (!e) return "não existe a espécie \"" + escrita.substr(0, 60) + "\"" + l.pals.parecidos(escrita, true) + ". Os ids estão no pals.txt";
        p.especie = e->id;

        for (const auto& [k, v] : j.items())
        {
            std::string erro;
            if (k == "nivel") erro = inteiro(v, k, 1, NIVEL_MAX, p.nivel);
            else if (k == "estrelas") erro = inteiro(v, k, 0, ESTRELAS_MAX, p.estrelas);
            else if (k == "alfa" || k == "raro" || k == "desperto")
            {
                if (!v.is_boolean()) return "\"" + k + "\" é true ou false, sem aspas";
                (k == "alfa" ? p.alfa : k == "raro" ? p.raro : p.desperto) = v;
            }
            else if (k == "sexo")
            {
                if (v != "Male" && v != "Female") return "\"sexo\" é \"Male\" (macho) ou \"Female\" (fêmea). Sem essa linha, o jogo sorteia";
                p.sexo = v == "Male" ? 1 : 2;
            }
            else if (k == "talentos") erro = grupo(v, k, TALENTO_MAX, {{"vida", &p.t_vida}, {"ataque", &p.t_ataque}, {"defesa", &p.t_defesa}});
            else if (k == "almas") erro = grupo(v, k, ALMA_MAX, {{"vida", &p.a_vida}, {"ataque", &p.a_ataque}, {"defesa", &p.a_defesa}, {"trabalho", &p.a_trabalho}});
            else if (k == "passivas" || k == "golpes")
            {
                const bool passiva = k == "passivas";
                const Lista& lista = passiva ? l.passivas : l.golpes;
                auto& quer = passiva ? p.passivas : p.golpes;
                std::vector<std::string> ids;
                if (erro = lista_de_ids(v, k, passiva ? PASSIVAS_MAX : GOLPES_MAX, ids); !erro.empty()) return erro;
                p.tem_passivas = p.tem_passivas || passiva;
                for (const auto& id : ids)
                {
                    const Linha* x = lista.por_id(id);
                    if (!x) return std::string("não existe ") + (passiva ? "a passiva" : "o golpe") + " \"" + id.substr(0, 60) + "\"" + lista.parecidos(id, true) + ". Os ids estão no " + k + ".txt";
                    if (!passiva && !Listas::pode(*x, p.especie)) return "o golpe \"" + x->id + "\" (" + x->pt + ") não serve em " + e->pt + ": veja a última coluna do golpes.txt";
                    if (std::find(quer.begin(), quer.end(), id) != quer.end()) return "\"" + id + "\" está repetido em \"" + k + "\"";
                    quer.push_back(id);
                }
            }
            else if (k == "trabalho_todos") erro = inteiro(v, k, 1, TRABALHO_MAX, p.trabalho_todos);
            else if (k == "trabalho")
            {
                if (!v.is_object()) return "\"trabalho\" é um grupo assim: { \"Mining\": 8 }. Para todos de uma vez: \"trabalho_todos\": 8";
                for (const auto& [nome, n] : v.items())
                {
                    const auto qual = std::find(TRABALHOS.begin(), TRABALHOS.end(), nome);
                    if (qual == TRABALHOS.end()) return "o trabalho \"" + nome.substr(0, 40) + "\" não existe; são: " + em_lista(TRABALHOS);
                    int nivel = 0;
                    if (erro = inteiro(n, "trabalho." + nome, 1, TRABALHO_MAX, nivel); !erro.empty()) return erro;
                    // A última coluna do pals.txt: "Handcraft 6, Mining 6". Sem ela, o jogo é que diz
                    if (!e->extra.empty() && (", " + e->extra).find(", " + nome + " ") == std::string::npos) return e->pt + " não faz o trabalho " + nome + ". Ele faz: " + e->extra;
                    p.trabalhos.push_back({static_cast<int>(qual - TRABALHOS.begin()) + 1, nivel});
                }
            }
            else if (k == "apelido")
            {
                if (!v.is_string()) return "\"apelido\" é um texto entre aspas";
                p.apelido = aparar(v);
                if (letras(p.apelido) > APELIDO_MAX) return "\"apelido\" vai até " + std::to_string(APELIDO_MAX) + " letras";
                if (std::any_of(p.apelido.begin(), p.apelido.end(), [](char c) { return static_cast<unsigned char>(c) < 32 || c == 127 || c == '|'; })) return "\"apelido\" tem um caractere que o jogo não aceita";
            }
            if (!erro.empty()) return erro;
        }
        return {};
    }

    std::string ler_digitado(const std::string& texto, const std::map<std::string, std::string>& modelos, const Listas& l, Digitado& d)
    {
        d = {};
        // Palavras; vírgula e + são separadores. ' ' não some: o nome vai de uma palavra a outra
        std::vector<std::string> t;
        std::string p;
        const auto fecha = [&] { if (!p.empty()) t.push_back(std::move(p)); p.clear(); };
        for (const char c : texto)
        {
            if (c == ' ' || c == '\t') fecha();
            else if (c == ',' || c == '+' || c == ':') { fecha(); if (c != ':') t.push_back(","); }
            else p += c;
        }
        fecha();
        size_t i = 0;
        const auto simples_em = [&](size_t n) { return n < t.size() ? chave(t[n]) : std::string(); };
        const auto pedaco = [&](size_t de, size_t n) {
            std::string r;
            for (size_t k = de; k < de + n && k < t.size(); ++k) r += (k > de ? " " : "") + t[k];
            return r;
        };
        // O nome mais comprido da lista que começa aqui: "Mestre de Combate" ganha de "Mestre"
        const auto nome_aqui = [&](size_t maior, const auto& existe) -> size_t {
            for (size_t n = std::min(maior, t.size() - i); n > 0; --n)
                if (existe(pedaco(i, n))) return n;
            return 0;
        };
        static const std::set<std::string> PALAVRAS = {"nv", "nivel", "lv", "estrela", "estrelas", "alfa", "lucky", "raro", "sorte", "desperto", "macho", "femea", "iv", "ivs", "talento", "talentos",
                                                       "alma", "almas", "trabalho", "trabalhos", "passiva", "passivas", "golpe", "golpes", "apelido", "calado", ","};
        const auto ate_palavra = [&] { // para mostrar o que não entendeu
            size_t n = 1;
            while (i + n < t.size() && !PALAVRAS.count(simples_em(i + n)) && simples_em(i + n).find_first_not_of("0123456789") != std::string::npos) ++n;
            return pedaco(i, n);
        };

        if (t.empty()) return "diga o Pal ou o modelo";
        if (const size_t m = nome_aqui(8, [&](const std::string& s) { return modelos.count(chave(s)) > 0; })) d.modelo = chave(pedaco(i, m)), i += m;
        else if (const size_t n = nome_aqui(l.pals.maior_nome(), [&](const std::string& s) { return l.pals.achar(s) != nullptr; })) d.pal["especie"] = l.pals.achar(pedaco(i, n))->id, i += n;
        else
        {
            const std::string s = ate_palavra();
            return "não achei o modelo nem o Pal \"" + s + "\"" + l.pals.parecidos(s, false);
        }

        const std::string especie = d.modelo.empty() ? d.pal["especie"].get<std::string>() : modelos.at(d.modelo);

        // 100 (para todos) ou 100/90/80
        const auto numeros = [&](const char* campo, const std::vector<const char*>& partes) -> std::string {
            const std::string s = simples_em(i);
            std::vector<int> v;
            for (size_t a = 0; a <= s.size();)
            {
                const size_t b = std::min(s.find('/', a), s.size());
                const std::string n = s.substr(a, b - a);
                if (n.empty() || n.size() > 4 || n.find_first_not_of("0123456789") != std::string::npos) return std::string("depois de \"") + campo + "\" vem um número";
                v.push_back(std::stoi(n));
                a = b + 1;
            }
            if (v.size() != 1 && v.size() != partes.size()) return std::string("em \"") + campo + "\" escreva um número só, ou " + std::to_string(partes.size()) + " separados por /";
            ++i;
            if (partes.size() == 1) d.pal[campo] = v[0];
            else
                for (size_t k = 0; k < partes.size(); ++k) d.pal[campo][partes[k]] = v.size() == 1 ? v[0] : v[k];
            return {};
        };
        const auto varios = [&](const char* campo, const Lista& lista) -> std::string {
            Json& r = d.pal[campo];
            if (!r.is_array()) r = Json::array();
            const size_t antes = r.size();
            while (i < t.size())
            {
                if (t[i] == ",") { ++i; continue; }
                const size_t n = nome_aqui(lista.maior_nome(), [&](const std::string& s) { return lista.achar(s) != nullptr; });
                if (!n) break;
                // Dois golpes de espécies diferentes podem ter o mesmo nome: fica o que serve neste Pal
                const auto iguais = lista.todas(pedaco(i, n));
                const auto serve = std::find_if(iguais.begin(), iguais.end(), [&](const Linha* x) { return &lista != &l.golpes || Listas::pode(*x, especie); });
                r.push_back((serve == iguais.end() ? iguais[0] : *serve)->id), i += n;
            }
            if (r.size() > antes && (i >= t.size() || PALAVRAS.count(simples_em(i)) || simples_em(i).find_first_not_of("0123456789") == std::string::npos)) return {};
            const std::string s = i < t.size() ? ate_palavra() : "";
            return s.empty() ? std::string("diga o nome depois de \"") + campo + "\"" : std::string("não achei em ") + campo + ": \"" + s + "\"" + lista.parecidos(s, false);
        };

        while (i < t.size())
        {
            const std::string k = simples_em(i);
            const std::string depois = simples_em(i + 1);
            std::string erro;
            if (k == ",") { ++i; continue; }
            if (k == "alfa" || k == "desperto") d.pal[k] = true, ++i;
            else if (k == "lucky" || k == "raro" || k == "sorte") d.pal["raro"] = true, ++i;
            else if (k == "macho" || k == "femea") d.pal["sexo"] = k == "macho" ? "Male" : "Female", ++i;
            else if (k == "calado") d.calado = true, ++i;
            else if (k == "nv" || k == "nivel" || k == "lv") ++i, erro = numeros("nivel", {""});
            else if (k == "estrela" || k == "estrelas") ++i, erro = numeros("estrelas", {""});
            else if (k == "iv" || k == "ivs" || k == "talento" || k == "talentos") ++i, erro = numeros("talentos", {"vida", "ataque", "defesa"});
            else if (k == "alma" || k == "almas") ++i, erro = numeros("almas", {"vida", "ataque", "defesa", "trabalho"});
            else if (k == "trabalho" || k == "trabalhos") ++i, erro = numeros("trabalho_todos", {""});
            else if (k == "passiva" || k == "passivas") ++i, erro = varios("passivas", l.passivas);
            else if (k == "golpe" || k == "golpes") ++i, erro = varios("golpes", l.golpes);
            else if (k == "apelido")
            {
                size_t n = 0;
                while (i + 1 + n < t.size() && t[i + 1 + n] != ",") ++n;
                if (!n) return "diga o nome depois de \"apelido\"";
                d.pal["apelido"] = pedaco(i + 1, n);
                i += 1 + n;
            }
            else if (k.find_first_not_of("0123456789") == std::string::npos) // "4 estrelas" ou só "60"
            {
                if (depois == "estrela" || depois == "estrelas")
                {
                    erro = numeros("estrelas", {""});
                    ++i;
                }
                else erro = numeros("nivel", {""});
            }
            else return "não entendi \"" + ate_palavra() + "\". As opções são: nv, estrelas, alfa, lucky, desperto, macho, femea, iv, almas, trabalho, passivas, golpes, apelido e calado";
            if (!erro.empty()) return erro;
        }
        return {};
    }

    std::string nome_do_trabalho(int qual) { return qual >= 1 && qual <= static_cast<int>(TRABALHOS.size()) ? TRABALHOS[static_cast<size_t>(qual) - 1] : "?"; }

    std::string descrever(const Pal& p, const Listas& l)
    {
        std::string r = l.pals.nome(p.especie);
        if (p.alfa) r += " alfa";
        if (p.raro) r += " lucky";
        if (p.desperto) r += " desperto";
        r += ", nível " + std::to_string(p.nivel);
        if (p.estrelas) r += ", " + std::to_string(p.estrelas) + (p.estrelas == 1 ? " estrela" : " estrelas");
        return r;
    }
}
