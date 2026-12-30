// O que não depende do core nem do jogo: as listas, a leitura do Pal, o que se digita no chat e o livro das entregas.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

#include "../AladoCriador/src/livro.hpp"
#include "../AladoCriador/src/pal.hpp"
#include "../AladoCriador/src/texto.hpp"

using namespace criador;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(std::string(a), std::string(b), __LINE__)
static bool tem(const std::string& onde, const std::string& t) { return onde.find(t) != std::string::npos; }
static std::string ler(const std::string& p) { std::ostringstream o; o << std::ifstream(p, std::ios::binary).rdbuf(); return o.str(); }

int main(int, char** v)
{
    const std::string M = v[1], REPO = v[2], CORE = v[3];
    Listas l;
    l.pals.ler(ler(M + "/pals.txt")), l.passivas.ler(ler(M + "/passivas.txt")), l.golpes.ler(ler(M + "/golpes.txt"));

    // --- As listas ---
    CONFERE(l.pals.quantos() == 287 && l.passivas.quantos() == 132 && l.golpes.quantos() == 300);
    IGUAL(l.pals.achar("  foxparks ")->id, "Kitsunebi");
    CONFERE(l.pals.por_id("Anubis") && !l.pals.por_id("anubis") && !l.pals.por_id("Foxparks"));
    IGUAL(l.passivas.achar("LENDARIO")->id, "Legend");
    IGUAL(l.passivas.achar("Demon's Hand")->id, "WorldTree_CraftSpeed"); // no jogo a aspa é outra
    CONFERE(l.golpes.todas("Presas Duplas").size() == 2);
    std::set<std::string> especies;
    for (const Linha* x : l.pals.inteira()) especies.insert(x->id);
    for (const Linha* g : l.golpes.inteira()) // toda espécie citada no golpes.txt existe
        if (g->extra != "todos")
        {
            std::istringstream f(g->extra);
            std::string e;
            while (std::getline(f, e, ',')) if (!especies.count(aparar(e))) ++erradas, std::cout << "ERRO: " << g->id << " cita " << e << "\n";
        }
    // Os ids são os mesmos das tabelas do alado-core
    const Json cp = Json::parse(ler(CORE + "/tabelas/pals.json")), cs = Json::parse(ler(CORE + "/tabelas/passivas.json"));
    for (const auto& e : especies) if (!cp.contains(e)) ++erradas, std::cout << "ERRO: o core não conhece " << e << "\n";
    for (const Linha* x : l.passivas.inteira()) if (!cs.contains(x->id)) ++erradas, std::cout << "ERRO: o core não conhece " << x->id << "\n";
    Lista ruim;
    ruim.ler("a b | x | y\nOk | Bom\nOk | Bom | Good\n../x | a | b\n# Nao | a | b\nSemNome | | \n");
    CONFERE(ruim.quantos() == 2 && ruim.por_id("Ok") && ruim.nome("SemNome") == "SemNome");

    // --- O Pal em JSON: chaves fixas e só ids ---
    Pal p;
    const auto le = [&](const char* t) { return ler_pal(Json::parse(t), l, p); };
    IGUAL(le(R"({"especie":"Anubis"})"), "");
    CONFERE(p.nivel == 1 && p.estrelas == 0 && p.sexo == 0 && p.t_vida == -1 && !p.tem_passivas && p.id_no_jogo() == "Anubis");
    IGUAL(le(R"({"especie":"Anubis","nivel":80,"estrelas":4,"sexo":"Female","alfa":true,"desperto":true,"talentos":{"vida":100,"defesa":0},"almas":{"trabalho":30},"passivas":["Legend"],"golpes":["Apocalypse","Unique_Anubis_Tackle"],"trabalho":{"Mining":9},"trabalho_todos":8,"apelido":" Faraó "})"), "");
    CONFERE(p.id_no_jogo() == "BOSS_Anubis" && p.sexo == 2 && p.t_vida == 100 && p.t_ataque == -1 && p.t_defesa == 0 && p.a_trabalho == 30 && p.passivas.size() == 1 && p.golpes.size() == 2 && p.trabalhos[0] == std::pair(8, 9) && p.trabalho_todos == 8 && p.apelido == "Faraó");
    IGUAL(descrever(p, l), "Anubis alfa desperto, nível 80, 4 estrelas");
    IGUAL(le(R"({"especie":"Anubis","passivas":[]})"), "");
    CONFERE(p.tem_passivas && p.passivas.empty());
    IGUAL(le(R"({"especie":"Anubs"})"), "não existe a espécie \"Anubs\"; parecidos: \"Anubis\". Os ids estão no pals.txt");
    CONFERE(tem(le(R"({"especie":"Foxparks"})"), "\"Kitsunebi\" (Foxparks)")); // nome não vale, mas o erro ensina o id
    IGUAL(le(R"({"especie":"BOSS_Anubis"})"), "o alfa se pede assim: \"especie\": \"Anubis\", \"alfa\": true");
    CONFERE(tem(le(R"({"especie":"Anubis","passivas":["Lendário"]})"), "\"Legend\" (Lendário)"));
    CONFERE(tem(le(R"({"especie":"Anubis","golpes":["Apocalipse"]})"), "\"Apocalypse\""));
    CONFERE(tem(le(R"({"especie":"SheepBall","golpes":["Unique_Anubis_Tackle"]})"), "não serve em Lamball"));
    CONFERE(tem(le(R"({"especie":"SheepBall","trabalho":{"Mining":5}})"), "Ele faz: Handcraft 1"));
    CONFERE(tem(le(R"({"especie":"SheepBall","trabalho":{"mineracao":5}})"), "são: EmitFlame, Watering"));
    CONFERE(tem(le(R"({"especie":"Anubis","sexo":"macho"})"), "\"Male\""));
    CONFERE(tem(le(R"({"especie":"Anubis","iv":100})"), "\"iv\" não existe; as chaves são: especie"));
    for (const char* t : {R"({})", R"([])", R"({"especie":5})", R"({"especie":"Anubis","nivel":0})", R"({"especie":"Anubis","nivel":81})", R"({"especie":"Anubis","nivel":1.5})", R"({"especie":"Anubis","nivel":"5"})",
                          R"({"especie":"Anubis","estrelas":5})", R"({"especie":"Anubis","alfa":1})", R"({"especie":"Anubis","talentos":100})", R"({"especie":"Anubis","talentos":{"hp":1}})", R"({"especie":"Anubis","talentos":{"vida":101}})",
                          R"({"especie":"Anubis","almas":{"vida":31}})", R"({"especie":"Anubis","passivas":"Legend"})", R"({"especie":"Anubis","passivas":["Legend","Legend"]})", R"({"especie":"Anubis","passivas":[1]})",
                          R"({"especie":"Anubis","passivas":["a","b","c","d","e"]})", R"({"especie":"Anubis","golpes":["a","b","c","d"]})", R"({"especie":"Anubis","trabalho":8})", R"({"especie":"Anubis","trabalho":{"Mining":11}})",
                          R"({"especie":"Anubis","trabalho_todos":0})", R"({"especie":"Anubis","apelido":"1234567890123456789012345"})", R"({"especie":"Anubis","apelido":"a|b"})", R"({"Especie":"Anubis"})"})
        if (le(t).empty()) ++erradas, std::cout << "ERRO: aceitou " << t << "\n"; else ++certas;
    CONFERE(juntar({{"nivel", 1}, {"raro", true}}, {{"nivel", 5}, {"raro", nullptr}}) == Json({{"nivel", 5}}));

    // --- O chat: aqui valem os nomes, e o resultado são ids ---
    const std::map<std::string, std::string> modelos = {{"lutador", "BlackGriffon"}, {"anubis-forte", "Anubis"}};
    Digitado d;
    const auto dig = [&](const std::string& t) { return ler_digitado(t, modelos, l, d); };
    const auto json = [&](const std::string& t) { const std::string e = dig(t); return e.empty() ? d.modelo + d.pal.dump() : "ERRO " + e; };
    IGUAL(json("anubis"), R"({"especie":"Anubis"})");
    IGUAL(json("Lamball 60 4 estrelas alfa"), R"({"alfa":true,"especie":"SheepBall","estrelas":4,"nivel":60})");
    IGUAL(json("kitsun noct, nível 10, estrelas 2, fêmea, lucky"), R"({"especie":"AmaterasuWolf_Dark","estrelas":2,"nivel":10,"raro":true,"sexo":"Female"})");
    IGUAL(json("anubis passivas Lendário + artesao transcendental, golpes apocalipse, canhão de pedra iv 100 trabalho 8"),
          R"({"especie":"Anubis","golpes":["Apocalypse","ThrowRock"],"passivas":["Legend","CraftSpeed_up3"],"talentos":{"ataque":100,"defesa":100,"vida":100},"trabalho_todos":8})");
    IGUAL(json("anubis passiva: viciado no trabalho trabalho 5"), R"({"especie":"Anubis","passivas":["PAL_Sanity_Down_2"],"trabalho_todos":5})"); // "trabalho" faz parte do nome
    IGUAL(json("anubis iv 100/90/80 almas 10/10/10/0"), R"({"almas":{"ataque":10,"defesa":10,"trabalho":0,"vida":10},"especie":"Anubis","talentos":{"ataque":90,"defesa":80,"vida":100}})");
    IGUAL(json("Lutador nv 80 apelido Rei do Gelo, calado"), R"(lutador{"apelido":"Rei do Gelo","nivel":80})");
    CONFERE(d.calado);
    IGUAL(json("anubis-forte"), "anubis-forte{}");
    // O mesmo nome em duas espécies: fica o golpe que serve no Pal pedido
    for (const Linha* g : l.golpes.todas("Presas Duplas"))
        IGUAL(json(l.pals.nome(g->extra) + " golpes Presas Duplas"), "{\"especie\":\"" + g->extra + "\",\"golpes\":[\"" + g->id + "\"]}");
    IGUAL(json("anubs nv 5"), "ERRO não achei o modelo nem o Pal \"anubs\"; parecidos: Anubis");
    CONFERE(tem(json("anubis passivas lendaro"), "parecidos: Lendário"));
    CONFERE(tem(json("anubis voador"), "não entendi \"voador\""));
    for (const char* t : {"", "  ", "anubis nv", "anubis nv x", "anubis iv 1/2", "anubis passivas", "anubis golpes nv 5", "anubis apelido", "anubis iv 99999"}) CONFERE(!dig(t).empty());
    // O que o chat monta sempre passa na leitura estrita
    for (const char* t : {"anubis passivas Lendário + artesao transcendental, golpes apocalipse iv 100 trabalho 8 almas 5", "lamball lucky macho"}) CONFERE(dig(t).empty() && ler_pal(d.pal, l, p).empty());

    // --- Os exemplos da documentação ---
    size_t blocos = 0;
    for (const char* doc : {"/README.md", "/docs/criar-pals.md", "/docs/loja.md"})
    {
        const std::string t = ler(REPO + doc);
        for (size_t a = 0; (a = t.find("```json\n{", a)) != std::string::npos;)
        {
            const size_t b = t.find("```", a + 8);
            Json j;
            const std::string e = ler_json(t.substr(a + 8, b - a - 8), j);
            a = b;
            if (!e.empty()) { ++erradas, std::cout << "ERRO em " << doc << ": " << e << "\n"; continue; }
            if (!j.contains("especie")) continue;
            for (const char* k : {"descricao", "aviso", "anuncio", "ativo"}) j.erase(k);
            ++blocos;
            if (const std::string x = ler_pal(j, l, p); !x.empty()) ++erradas, std::cout << "ERRO em " << doc << ": " << x << "\n"; else ++certas;
        }
        for (size_t a = 0; (a = t.find("!darpal Fulano ", a)) != std::string::npos;)
        {
            a += 15;
            const std::string x = t.substr(a, t.find_first_of("`\n", a) - a);
            const std::map<std::string, std::string> m = {{"trabalhador", "Anubis"}, {"lutador", "BlackGriffon"}, {"montaria", "JetDragon"}, {"mascote", "SheepBall"}, {"guerreiro", "Anubis"}};
            if (const std::string e = ler_digitado(aparar(x), m, l, d); !e.empty()) ++erradas, std::cout << "ERRO em " << doc << ": " << x << ": " << e << "\n"; else ++certas;
        }
    }
    CONFERE(blocos >= 3);

    // --- Tempos e JSON ---
    int64_t s = 0;
    CONFERE(ler_tempo("20s", s) && s == 20 && ler_tempo("90d", s) && s == 7776000 && ler_tempo("1d 12h", s) && s == 129600 && ler_tempo("10min", s) && s == 600);
    for (const char* t : {"", "20", "x", "90 dias", "20 s", "5m", "1semana", "20S", "0s", "1d  12h", " 1d", "1,5h"}) if (ler_tempo(t, s)) ++erradas, std::cout << "ERRO: aceitou o tempo " << t << "\n"; else ++certas;
    Json j;
    CONFERE(ler_json("{ // oi\n \"a\": 1, }", j).empty() && tem(ler_json("{\n\"a\": 1\n\"b\": 2 }", j), "linha 3"));

    // --- O livro ---
    const std::string A = "/tmp/entregas.json";
    {
        Livro b;
        CONFERE(b.carregar(A).empty());
        Entrega e;
        e.uid = "U1", e.compra = "c1", e.pedido = {{"x", 1}}, e.pal = {{"especie", "Anubis"}};
        IGUAL(b.nova(e).id, "p1");
        e.compra = "c2", e.estado = "criando";
        IGUAL(b.nova(e).id, "p2");
        e.compra = "", e.estado = "entregue", e.feita = 100, e.faltou = {"nivel"};
        b.nova(e);
        CONFERE(b.gravar() && b.esperando() == 2);
    }
    {
        Livro b;
        CONFERE(b.carregar(A).empty() && b.todas().size() == 3 && b.da_compra("c1")->id == "p1" && !b.da_compra("") && !b.achar("p9") && !b.achar("x") && b.achar("p3")->faltou.size() == 1);
        const auto i = b.interrompidas();
        CONFERE(i.size() == 1 && i[0].id == "p2" && b.achar("p2")->estado == "conferir" && b.esperando() == 1);
        b.achar("p2")->feita = 500;
        b.limpar(200);
        CONFERE(b.todas().size() == 2 && !b.achar("p3"));
        b.limpar(1000);
        CONFERE(b.todas().size() == 1); // a que espera nunca vence
        IGUAL(b.nova({}).id, "p4");      // número não se repete
    }
    std::ofstream(A) << "{ quebrado";
    Livro b;
    CONFERE(tem(b.carregar(A), "estragado") && std::filesystem::exists(A + ".estragado") && b.nova({}).id == "p100000");

    std::cout << "puro: " << certas << " certas, " << erradas << " erradas\n";
    return erradas != 0;
}
