// Carrega o AladoComandos compilado e o AladoCriador com um jogo de mentira, num core de mentira, e digita no chat. O registro de ações é o
// de verdade, do alado-core: os parâmetros são conferidos como no servidor. Um segundo passa quando o teste manda.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <sstream>

#include <dlfcn.h>
#include <time.h>
#include <sys/stat.h>

#include "alado/alado.h"
#include "puro/acoes.hpp"

#include "jogo_falso.hpp"

using alado::Json;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(std::string(a), std::string(b), __LINE__)

struct AladoModulo { std::string nome, config, pasta; };

static const std::string ADM = "A0000000000000000000000000000001", ANA = "B0000000000000000000000000000002", BIA = "C0000000000000000000000000000003";

struct Mundo
{
    AladoModulo m, criador;
    alado::Acoes acoes;
    std::vector<std::pair<int, std::string>> log;
    std::vector<std::pair<std::string, Json>> registros, eventos;
    std::vector<std::pair<std::string, std::string>> avisos, janelas; // uid, texto
    std::vector<std::pair<std::string, Json>> feitas;                 // ação, dados
    std::vector<std::pair<AladoTempoFn, void*>> tarefas;
    std::vector<std::tuple<std::string, AladoEventoFn, void*>> ouvintes;
    AladoGanchoFn chat = nullptr;
    void* chat_meu = nullptr;
    int ordem = 0;
    std::map<std::string, std::string> online = {{ADM, "Asa Branca [ADM]"}, {ANA, "Ana"}, {BIA, "Bia Lima"}};
    std::vector<std::pair<AladoTempoFn, void*>> relogios;
    std::vector<std::string> anuncios;
    JogoFalso jogo;
    std::map<std::string, std::vector<std::string>> time, caixa; // uid -> ids dos Pals
    int vagas_na_caixa = 60;                                     // 2 páginas de 30
    std::set<std::string> sem_corpo;
};
static Mundo* w = nullptr;
extern "C" JogoFalso* jogo_falso() { return &w->jogo; }

// O relógio do módulo é este: a função daqui vale também dentro do modulo.so
static int64_t g_relogio = 1000;
extern "C" int clock_gettime(clockid_t, struct timespec* t)
{
    t->tv_sec = g_relogio, t->tv_nsec = 0;
    return 0;
}

static int32_t chamar(const std::string& nome, const Json& d, Json* corpo = nullptr)
{
    const alado::Resposta r = w->acoes.executar(nome, d, {alado::Origem::modulo, "comandos", {}}, 0);
    if (corpo) *corpo = r.corpo;
    return r.codigo;
}

struct Digitou { std::string uid, texto; };

static const AladoApi API = {
    ALADO_CONTRATO, sizeof(AladoApi),
    [](AladoModulo* m, int32_t n, const char* t) { w->log.push_back({n, m->nome + ": " + t}); },
    [](AladoModulo*, const char* tipo, const char* d) -> int32_t { w->registros.push_back({tipo, Json::parse(d)}); return 1; },
    [](AladoModulo* m) -> const char* { return m->config.c_str(); },
    [](AladoModulo* m) -> const char* { return m->pasta.c_str(); },
    [](AladoModulo* m, const char* nome, const char* def, AladoAcaoFn f, void* meu) -> int32_t {
        const std::string e = w->acoes.criar(nome, m->nome, def, true, [f, meu](const Json& d, const alado::Origem&) {
            alado::Resposta r;
            f(d.dump().c_str(), "", [](void* p, int32_t c, const char* j) { static_cast<alado::Resposta*>(p)->codigo = c, static_cast<alado::Resposta*>(p)->corpo = Json::parse(j); }, &r, meu);
            return r;
        });
        if (!e.empty()) std::cout << "ação recusada: " << e << "\n";
        return e.empty();
    },
    [](AladoModulo*, const char* nome, const char* d, AladoDevolver receber, void* para) -> int32_t {
        Json c;
        const int32_t r = chamar(nome, Json::parse(d), &c);
        if (receber) receber(para, r, c.dump().c_str());
        return r;
    },
    [](AladoModulo*, const char* n, AladoEventoFn f, void* meu) -> int32_t { w->ouvintes.push_back({n, f, meu}); return 1; },
    [](AladoModulo*, const char* n, const char* d) -> int32_t { w->eventos.push_back({n, Json::parse(d)}); return 1; },
    [](AladoModulo*, const char*, uint32_t, const void*) -> int32_t { return 1; },
    [](AladoModulo*, const char*, uint32_t) -> const void* { return nullptr; },
    [](AladoModulo*, uint32_t, AladoTempoFn f, void* meu) -> int32_t { w->relogios.push_back({f, meu}); return 1; },
    [](AladoModulo*, uint32_t, AladoTempoFn f, void* meu) -> int32_t { w->tarefas.push_back({f, meu}); return 1; },
    [](AladoModulo*, int32_t) {},
    [](AladoModulo*, const char* f, int32_t fase, int32_t ordem, AladoGanchoFn g, void* meu) -> int32_t {
        if (std::string(f) != "/Script/Pal.PalPlayerController:EnterChat_Receive" || fase != ALADO_PERMISSAO) return 0;
        w->chat = g, w->chat_meu = meu, w->ordem = ordem;
        return 1;
    },
    [](const AladoChamada*, const char*, int32_t*) -> void* { return nullptr; },
    [](const AladoChamada* c, const char* nome, char* destino, int32_t cabe) -> int32_t {
        if (std::string(nome) != "Message") return -1;
        const std::string& t = static_cast<Digitou*>(c->parametros)->texto;
        if (destino && cabe > 0) std::snprintf(destino, static_cast<size_t>(cabe), "%s", t.c_str());
        return static_cast<int32_t>(t.size());
    },
    [](void* o, char d[33]) -> int32_t { std::snprintf(d, 33, "%s", static_cast<Digitou*>(o)->uid.c_str()); return d[0] != 0; },
    [](const char* uid, int32_t) -> void* { return w->online.count(uid) && !w->sem_corpo.count(uid) ? w : nullptr; },
};

static void acoes_do_core()
{
    using alado::Origem;
    using alado::Resposta;
    auto& a = w->acoes;
    a.tipo("jogador", [](Json& v, Resposta& r) {
        if (v.is_string() && w->online.count(v)) return true;
        r = Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
        return false;
    });
    a.tipo("item", [](Json& v, Resposta& r) {
        if (v.is_string()) return true;
        r = Resposta::falha(404, "item_desconhecido", "não existe o item");
        return false;
    });
    const auto criar = [&](const char* n, const char* def, std::function<Resposta(const Json&)> f) {
        const std::string e = a.criar(n, "core", def, true, [n = std::string(n), f](const Json& d, const Origem&) { w->feitas.push_back({n, d}); return f(d); });
        if (!e.empty()) ++erradas, std::cout << "ERRO: " << e << "\n";
    };
    const auto certo = [](const Json&) { return Resposta::certo(Json::object()); };
    criar("jogador.listar", R"({"leitura":true})", [](const Json&) {
        Json l = Json::array();
        for (const auto& [u, n] : w->online) l.push_back({{"uid", u}, {"nome", n}});
        return Resposta::certo(l);
    });
    criar("jogador.ver", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d) { return Resposta::certo({{"uid", d["jogador"]}, {"nome", w->online[d["jogador"]]}, {"montado", w->jogo.montado}}); });
    const auto pals = [](const std::vector<std::string>& ids, size_t de, size_t quantos) {
        Json l = Json::array();
        for (size_t i = de; i < ids.size() && i < de + quantos; ++i) l.push_back({{"id", ids[i]}, {"vaga", i - de + 1}});
        return l;
    };
    criar("jogador.time", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [pals](const Json& d) { return Resposta::certo({{"jogador", d["jogador"]}, {"pals", pals(w->time[d["jogador"]], 0, 5)}}); });
    criar("jogador.caixa", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"pagina":{"tipo":"inteiro","min":1,"padrao":1}}})", [pals](const Json& d) {
        const auto& c = w->caixa[d["jogador"]];
        return Resposta::certo({{"paginas", w->vagas_na_caixa / 30}, {"vagas_por_pagina", 30}, {"pals_na_caixa", c.size()}, {"pals", pals(c, (d["pagina"].get<size_t>() - 1) * 30, 30)}});
    });
    criar("item.dar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true},"quantidade":{"tipo":"inteiro","padrao":1}}})", certo);
    criar("jogador.teleportar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"ate":{"tipo":"jogador"}}})", certo);
    criar("mundo.horario", R"({"leitura":true})", certo);
    criar("mensagem.anunciar", R"({"parametros":{"texto":{"tipo":"texto","obrigatorio":true},"onde":{"tipo":"texto","valores":["tela","chat"],"padrao":"tela"}}})", [](const Json& d) { w->anuncios.push_back((d["onde"] == "chat" ? "chat: " : "") + d["texto"].get<std::string>()); return Resposta::certo(); });
    a.criar("mensagem.avisar", "core", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","min":1,"obrigatorio":true}}})", true, [](const Json& d, const Origem&) { w->avisos.push_back({d["jogador"], d["texto"]}); return Resposta::certo(); });
    a.criar("mensagem.janela", "core", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","obrigatorio":true},"titulo":{"tipo":"texto","padrao":""}}})", true, [](const Json& d, const Origem&) {
        w->janelas.push_back({d["jogador"], d["titulo"].get<std::string>() + "|" + d["texto"].get<std::string>()});
        return Resposta::certo();
    });
}

static const std::string COMANDOS = "/tmp/m/AladoComandos", CRIADOR = "/tmp/m/AladoCriador";

static void evento(const std::string& n, const Json& d)
{
    for (const auto& [nome, f, meu] : w->ouvintes)
        if (nome == n) f(n.c_str(), d.dump().c_str(), meu);
}
static std::string digita(const std::string& uid, const std::string& texto)
{
    w->avisos.clear(), w->janelas.clear(), w->anuncios.clear(), w->feitas.clear(), w->registros.clear(), w->eventos.clear();
    Digitou d{uid, texto};
    AladoChamada c{&d, &d, nullptr, 0};
    w->chat(&c, w->chat_meu);
    if (!c.cancelada) return "(chat)";
    auto t = std::move(w->tarefas);
    w->tarefas.clear();
    for (const auto& [f, meu] : t) f(meu);
    std::string r;
    for (const auto& [u, x] : w->janelas) r += "[" + x + "]";
    for (const auto& x : w->anuncios) r += "<" + x + ">";
    for (const auto& [u, x] : w->avisos) r += u == uid ? x : "(outro) " + x;
    return r;
}
static bool no_log(const std::string& t)
{
    for (const auto& [n, x] : w->log) if (x.find(t) != std::string::npos) return true;
    return false;
}
static bool tem(const std::string& onde, const std::string& t) { return onde.find(t) != std::string::npos; }
static std::string ler(const std::string& p)
{
    std::ostringstream o;
    o << std::ifstream(p, std::ios::binary).rdbuf();
    return o.str();
}
static Json json_de(const std::string& p) { return Json::parse(ler(p), nullptr, true, true); }
static bool ligar_um(AladoModulo& m, const std::string& pasta, const Json& config)
{
    static int n = 0;
    m = {m.nome, config.dump(), pasta};
    const std::string copia = "/tmp/modulo-" + std::to_string(++n) + ".so"; // o módulo é um por processo: cada partida carrega uma cópia
    std::filesystem::copy_file(pasta + "/modulo.so", copia, std::filesystem::copy_options::overwrite_existing);
    void* l = dlopen(copia.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!l) return std::cout << dlerror() << "\n", false;
    return reinterpret_cast<AladoIniciarFn>(dlsym(l, "alado_modulo_iniciar"))(&API, &m) == 1;
}
// Liga o servidor: o core de mentira, o AladoComandos e o AladoCriador, com o que está em /tmp/m
static JogoFalso g_jogo; // como o jogo está quando o servidor liga
static std::string quem_recebe; // o jogador da captura
static void ligar(Json comandos = {}, Json criador = {})
{
    delete w;
    w = new Mundo;
    w->jogo = g_jogo;
    w->jogo.capturou = [](PalFalso& p) {
        p.dono = quem_recebe;
        auto& t = w->time[quem_recebe];
        auto& c = w->caixa[quem_recebe];
        p.vaga = static_cast<int>(t.size() < 5 ? t.size() : c.size());
        (t.size() < 5 ? t : c).push_back(p.id);
    };
    acoes_do_core();
    w->m.nome = "comandos", w->criador.nome = "criador";
    if (comandos.is_null()) comandos = json_de(COMANDOS + "/config.json");
    comandos["grupos"] = {{"admin", {ADM}}, {"vip", {BIA}}};
    comandos["intervalo_ms"] = 0;
    CONFERE(ligar_um(w->m, COMANDOS, comandos));
    CONFERE(ligar_um(w->criador, CRIADOR, criador.is_null() ? json_de(CRIADOR + "/config.json") : criador));
    evento("core.pronto", {{"versao", "1.0.0"}});
    for (const auto& [f, meu] : w->relogios) f(meu); // o primeiro passo só acerta o relógio
}
static void passar(int segundos)
{
    for (int i = 0; i < segundos; ++i)
    {
        ++g_relogio;
        for (const auto& [f, meu] : w->relogios) f(meu);
    }
}
static void entra(const std::string& uid) { evento("jogador.pronto", {{"uid", uid}, {"nome", w->online[uid]}}); }
static void sai(const std::string& uid) { evento("jogador.saiu", {{"uid", uid}, {"nome", w->online[uid]}}); }
static void limpar() { w->avisos.clear(), w->anuncios.clear(), w->eventos.clear(), w->registros.clear(); }
static std::string anuncios()
{
    std::string r;
    for (const auto& x : w->anuncios) r += "<" + x + ">";
    for (const auto& [u, x] : w->avisos) r += w->online[u] + ": " + x + ";";
    limpar();
    return r;
}

static Json faz(const std::string& acao, const Json& d, int codigo = 200)
{
    Json c;
    const int r = chamar(acao, d, &c);
    if (r != codigo) ++erradas, std::cout << "ERRO: " << acao << " respondeu " << r << ": " << c << "\n"; else ++certas;
    return r >= 200 && r < 300 ? c["dados"] : c;
}

int main()
{
    std::filesystem::create_directories("/tmp/m");
    std::filesystem::copy("/comandos/saida/AladoComandos", COMANDOS, std::filesystem::copy_options::recursive);
    std::filesystem::copy("/repo/AladoCriador", CRIADOR, std::filesystem::copy_options::recursive);
    std::filesystem::copy_file("/tmp/modulo.so", CRIADOR + "/modulo.so");
    std::string l;
    Json r;
    quem_recebe = ANA;

    // --- 1. Como sai da Release ---
    ligar();
    for (const auto& [n, t] : w->log) if (n <= ALADO_AVISO) ++erradas, std::cout << "ERRO: aviso na configuração de fábrica: " << t << "\n";
    CONFERE(no_log("criador: 4 modelos prontos"));
    for (const auto& u : {ADM, ANA, BIA}) entra(u);
    for (const char* c : {"!darpal ana anubis", "!pals", "!palcancelar p1", "!palrepetir p1", "!palrecarregar"}) IGUAL(digita(ANA, c), "Você não pode usar este comando.");
    IGUAL(digita(ADM, "!darpal ana anubis nv 60 alfa"), "Anubis alfa, nível 60 para Ana: a caminho (p1)");
    limpar();
    passar(18); // os 20 s depois de entrar
    CONFERE(w->jogo.criados.empty());
    passar(10);
    CONFERE(w->jogo.criados == std::vector<std::string>{"BOSS_Anubis 60"} && w->jogo.pals[0].golpes && w->jogo.pals[0].aplicado == 2);
    CONFERE(w->eventos.size() == 1 && w->eventos[0].first == "criador.entregue" && w->registros[0].first == "criador");
    CONFERE(w->eventos[0].second["onde"] == "time" && w->eventos[0].second["vaga"] == 1 && w->eventos[0].second["estado"] == "entregue" && w->eventos[0].second["id_pal"] == "PAL1");
    IGUAL(anuncios(), "Ana: Você recebeu Anubis alfa, nível 60! Está no seu time.;");
    IGUAL(digita(ADM, "!darpal ana mascote calado"), "Lamball lucky, nível 1 para Ana: a caminho (p2)");
    limpar();
    passar(6);
    CONFERE(w->eventos.size() == 1 && w->eventos[0].second["aviso"] == "nao" && w->eventos[0].second["modelo"] == "mascote"); // evento sai mesmo calado
    IGUAL(anuncios(), "");
    l = digita(ADM, "!pals");
    CONFERE(tem(l, "[Criador de Pals|Modelos:\n- lutador: Shadowbeak de combate") && tem(l, "- trabalhador:"));
    l = digita(ADM, "!pals lendario");
    CONFERE(tem(l, "Passivas:\n- Lendário / Legend (Legend)"));
    IGUAL(digita(ADM, "!pals xyzxyz"), "Não deu: não achei \"xyzxyz\" nas listas.");
    IGUAL(digita(ADM, "!darpal ana anubs"), "Não deu: não achei o modelo nem o Pal \"anubs\"; parecidos: Anubis.");
    IGUAL(digita(ADM, "!darpal ninguem anubis"), "Não achei esse jogador no servidor.");

    // --- 2. Loja: a mesma compra nunca vira dois Pals ---
    const Json compra = {{"jogador", ANA}, {"modelo", "lutador"}, {"pal", {{"nivel", 70}}}, {"compra", "compra-1"}, {"de", "Loja"}, {"anuncio", "chat"}};
    r = faz("criador.entregar", compra);
    CONFERE(r["estado"] == "fila" && r["entrega"] == "p3" && r["repetido"] == false && r["pal"]["nivel"] == 70 && r["pal"]["especie"] == "BlackGriffon");
    CONFERE(faz("criador.entregar", compra)["repetido"] == true);
    limpar();
    passar(10);
    IGUAL(anuncios(), "<chat: Ana recebeu Shadowbeak, nível 70, 4 estrelas!>Ana: Loja te deu Shadowbeak, nível 70, 4 estrelas! Está no seu time.;");
    r = faz("criador.entregar", compra);
    CONFERE(r["repetido"] == true && r["estado"] == "entregue" && w->jogo.criados.size() == 3);
    Json outra = compra;
    outra["pal"]["nivel"] = 80;
    IGUAL(faz("criador.entregar", outra, 409)["erro"].get<std::string>(), "compra_repetida");
    CONFERE(faz("criador.entrega", {{"compra", "compra-1"}})["estado"] == "entregue");
    CONFERE(faz("criador.entregas", {{"jogador", ANA}, {"estado", "entregue"}}).size() == 3);
    faz("criador.entrega", {{"compra", "nada"}}, 404);
    faz("criador.entrega", Json::object(), 400);
    faz("criador.entregar", {{"jogador", "Ana"}, {"modelo", "lutador"}}, 400); // só uid
    faz("criador.entregar", {{"jogador", ANA}, {"modelo", "nada"}}, 404);
    faz("criador.entregar", {{"jogador", ANA}}, 400);
    CONFERE(tem(faz("criador.entregar", {{"jogador", ANA}, {"pal", {{"especie", "Foxparks"}}}}, 400)["mensagem"], "\"Kitsunebi\""));
    CONFERE(faz("criador.modelos", Json::object()).size() == 4 && faz("criador.nomes", {{"lista", "passivas"}}).size() == 132 && faz("criador.nomes", {{"lista", "pals"}, {"texto", "kitsun"}}).size() >= 2);

    // --- 3. Quem está fora recebe quando entra ---
    const std::string FORA = "D0000000000000000000000000000004";
    r = faz("criador.entregar", {{"jogador", FORA}, {"pal", {{"especie", "SheepBall"}}}, {"compra", "c-fora"}});
    CONFERE(r["estado"] == "fila" && r["motivo"] == "offline");
    faz("criador.entregar", {{"jogador", FORA}, {"modelo", "lutador"}, {"esperar_offline", false}}, 409);
    passar(100);
    w->online[FORA] = "Zé";
    quem_recebe = FORA;
    limpar();
    entra(FORA);
    passar(27);
    IGUAL(anuncios(), "Zé: Você recebeu Lamball, nível 1! Está no seu time.;");

    sai(FORA); // saiu com um pedido na fila: espera de novo
    digita(ADM, "!darpal ana mascote");
    IGUAL(faz("criador.entregar", {{"jogador", FORA}, {"modelo", "mascote"}})["motivo"].get<std::string>(), "offline");
    digita(ADM, "!palcancelar p5"), digita(ADM, "!palcancelar p6");

    // --- 4. Montado, morto e caixa cheia: espera e diz o porquê, uma vez só ---
    quem_recebe = ANA;
    w->jogo.montado = true;
    digita(ADM, "!darpal ana mascote");
    limpar();
    passar(30);
    IGUAL(anuncios(), "Ana: Desmonte para receber Lamball lucky, nível 1.;");
    CONFERE(tem(digita(ADM, "!pals"), "Na fila:\n- p7: Lamball lucky, nível 1 para Ana (está montado)"));
    w->jogo.montado = false;
    w->time[ANA] = {"1", "2", "3", "4", "5"};
    w->caixa[ANA].assign(60, "x");
    limpar();
    passar(30);
    IGUAL(anuncios(), "Ana: Sua caixa de Pals está cheia. Libere uma vaga para receber Lamball lucky, nível 1.;");
    const size_t criados = w->jogo.criados.size();
    w->caixa[ANA].resize(35);
    passar(8);
    IGUAL(anuncios(), "Ana: Você recebeu Lamball lucky, nível 1! Está na caixa de Pals, página 2.;");
    CONFERE(w->jogo.criados.size() == criados + 1 && faz("criador.entrega", {{"entrega", "p7"}})["vaga"] == 6);
    w->time[ANA].clear();
    evento("jogador.morreu", {{"uid", ANA}, {"nome", "Ana"}});
    digita(ADM, "!darpal ana mascote");
    passar(15);
    CONFERE(w->jogo.criados.size() == criados + 1);
    IGUAL(digita(ADM, "!palcancelar p8"), "p8 saiu da fila: Lamball lucky, nível 1 de Ana");
    CONFERE(w->eventos[0].first == "criador.cancelado");
    CONFERE(tem(digita(ADM, "!palcancelar p8"), "não está mais na fila"));
    passar(20);
    CONFERE(w->jogo.criados.size() == criados + 1);

    // --- 5. O jogo não colabora ---
    w->jogo.teimosia = 2; // desfaz os golpes duas vezes: escreve de novo
    digita(ADM, "!darpal ana lutador");
    passar(10);
    CONFERE(w->jogo.pals.back().aplicado == 4 && faz("criador.entrega", {{"entrega", "p9"}})["estado"] == "entregue");
    w->jogo.nunca = "passivas";
    digita(ADM, "!darpal ana lutador");
    limpar();
    passar(12);
    r = faz("criador.entrega", {{"entrega", "p10"}});
    CONFERE(r["estado"] == "parcial" && r["faltou"][0] == "passivas: Lendário");
    CONFERE(w->eventos[0].first == "criador.entregue" && tem(anuncios(), "Você recebeu"));
    w->jogo.nunca = "";
    w->jogo.cria = false;
    digita(ADM, "!darpal ana lutador");
    limpar();
    passar(40);
    r = faz("criador.entrega", {{"entrega", "p11"}});
    CONFERE(r["estado"] == "falhou" && w->eventos.size() == 1 && w->eventos[0].first == "criador.falhou");
    IGUAL(anuncios(), "Ana: Não consegui entregar Shadowbeak, nível 60, 4 estrelas. Fale com um admin: entrega p11.;");
    w->jogo.cria = true;
    IGUAL(digita(ADM, "!palrepetir p11"), "p11 de volta na fila: Shadowbeak, nível 60, 4 estrelas para Ana");
    passar(10);
    CONFERE(faz("criador.entrega", {{"entrega", "p11"}})["estado"] == "entregue");
    CONFERE(tem(digita(ADM, "!palrepetir p11"), "está assim: entregue"));
    w->jogo.captura = false; // criou, mas não passou para o jogador: tira do mundo e tenta 3 vezes
    size_t antes = w->jogo.criados.size(), no_mundo = w->jogo.pals.size();
    digita(ADM, "!darpal ana lutador");
    passar(120);
    CONFERE(w->jogo.criados.size() == antes + 3 && w->jogo.pals.size() == no_mundo && faz("criador.entrega", {{"entrega", "p12"}})["estado"] == "falhou");
    w->jogo.captura = true;
    w->jogo.aparece = false; // o jogo aceitou criar, mas o Pal não veio
    digita(ADM, "!darpal ana lutador");
    passar(120);
    r = faz("criador.entregas", {{"quantas", 1}})[0];
    CONFERE(r["estado"] == "falhou" && w->jogo.pals.size() == no_mundo && w->jogo.criados.size() == antes + 6);
    IGUAL(faz("criador.cancelar", {{"entrega", r["entrega"]}}, 409)["erro"].get<std::string>(), "tarde_demais");
    w->jogo.aparece = true;

    // --- 6. O servidor caiu no meio: não entrega de novo sozinho ---
    digita(ADM, "!darpal ana mascote");
    passar(1);
    IGUAL(json_de(CRIADOR + "/dados/entregas.json")["entregas"].back()["estado"].get<std::string>(), "criando"); // no disco antes de mexer no jogo
    faz("criador.entregar", {{"jogador", BIA}, {"modelo", "mascote"}, {"compra", "c-bia"}});
    ligar();
    CONFERE(no_log("criador: 4 modelos prontos; 1 na fila") && no_log("p14: Lamball lucky, nível 1 para Ana: conferir"));
    CONFERE(w->eventos[0].first == "criador.falhou" && w->eventos[0].second["estado"] == "conferir");
    quem_recebe = BIA;
    for (const auto& u : {ADM, ANA, BIA}) entra(u);
    limpar();
    passar(27);
    IGUAL(anuncios(), "Bia Lima: Você recebeu Lamball lucky, nível 1! Está no seu time.;"); // a que esperava continua
    CONFERE(w->jogo.criados.size() == 1);
    CONFERE(faz("criador.entregar", compra)["repetido"] == true); // a compra de antes continua conhecida

    // --- 7. Recarregar sem reiniciar ---
    std::ofstream(CRIADOR + "/modelos/bravo.json") << "{ \"especie\": \"Anubis\", \"passivas\": [\"Lendário\"], }";
    std::ofstream(CRIADOR + "/modelos/anubis.json") << "{ \"especie\": \"Anubis\" }";
    std::ofstream(CRIADOR + "/modelos/torto.json") << "{ \"especie\": \"Anubis\"\n \"nivel\": 5 }";
    l = digita(ADM, "!palrecarregar");
    CONFERE(tem(l, "4 modelos prontos. Confira:") && tem(l, "modelos/bravo.json ficou de fora: não existe a passiva \"Lendário\"; parecidos: \"Legend\"") && tem(l, "anubis-forte.json") && tem(l, "modelos/torto.json ficou de fora: erro perto da linha 2"));
    std::ofstream(CRIADOR + "/modelos/bravo.json") << "{ \"especie\": \"Anubis\", \"passivas\": [\"Legend\"], \"aviso\": \"janela\", }";
    std::filesystem::remove(CRIADOR + "/modelos/anubis.json"), std::filesystem::remove(CRIADOR + "/modelos/torto.json");
    IGUAL(digita(ADM, "!palrecarregar"), "5 modelos prontos");
    digita(ADM, "!darpal bia bravo");
    limpar(), w->janelas.clear();
    passar(8);
    CONFERE(w->janelas.size() == 1 && w->janelas[0].second == "Criador de Pals|Você recebeu Anubis, nível 1! Está no seu time." && w->avisos.empty());
    const std::string cfg = ler(CRIADOR + "/config.json");
    std::ofstream(CRIADOR + "/config.json") << R"({"aviso":"nao","anuncio":"tela","espera":"5s","historico":"7 dias","tentativas":0,"nada":1,"textos":{"anuncio":"Olha: {nome}"}})";
    l = digita(ADM, "!palrecarregar");
    CONFERE(tem(l, "\"historico\" é um tempo de \"1d\" a \"3650d\", ou \"sempre\", com o número colado") && tem(l, "\"tentativas\" é um número inteiro de 1 a 10") && tem(l, "\"nada\" não existe"));
    digita(ADM, "!darpal bia lutador");
    limpar();
    passar(8);
    IGUAL(anuncios(), "<Olha: Bia Lima>");
    std::ofstream(CRIADOR + "/config.json") << "{ \"aviso\": \"nao\", }";
    CONFERE(tem(digita(ADM, "!palrecarregar"), "vírgula sobrando"));
    std::ofstream(CRIADOR + "/config.json") << cfg;

    // --- 8. O jogo mudou numa atualização: recusa, não derruba ---
    g_jogo.pronto = false;
    ligar();
    CONFERE(no_log("o jogo não tem mais PalUtility"));
    faz("criador.entregar", {{"jogador", ANA}, {"modelo", "lutador"}}, 503);
    entra(ANA);
    passar(30);
    CONFERE(w->jogo.criados.empty());

    std::cout << "modulo: " << certas << " certas, " << erradas << " erradas\n";
    return erradas != 0;
}
