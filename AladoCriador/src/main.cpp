// AladoCriador: dá a um jogador um Pal montado do jeito que se quiser. Aqui ficam as ações, os comandos, a fila e os avisos; criar o
// Pal dentro do jogo é do jogo.cpp. O pedido entra na fila, e um passo por segundo leva a entrega até o fim: o jogo precisa desse tempo.
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>

#include <alado/alado.hpp>

#include "jogo.hpp"
#include "livro.hpp"
#include "pal.hpp"
#include "texto.hpp"

using alado::Json;
using alado::Resposta;
using namespace criador;

namespace
{
    constexpr double APARECER_S = 15, CAPTURAR_S = 15, DESCANSO_S = 10; // prazos do jogo, e a pausa entre uma tentativa e outra
    constexpr double CAPTURA_MIN_S = 2;                               // antes disso o jogo ainda está passando o Pal para o jogador
    constexpr int AJUSTES = 4;                                        // quantas vezes reescrever o que não ficou
    constexpr size_t TIME = 5, FILA_MAX = 2000, PAGINA = 900;

    // Os mesmos do config.json
    const std::map<std::string, std::string> TEXTOS = {
        {"recebeu", "Você recebeu {pal}! {onde}"},
        {"recebeu_de", "{de} te deu {pal}! {onde}"},
        {"no_time", "Está no seu time."},
        {"na_caixa", "Está na caixa de Pals, página {pagina}."},
        {"desmonte", "Desmonte para receber {pal}."},
        {"cheio", "Sua caixa de Pals está cheia. Libere uma vaga para receber {pal}."},
        {"falhou", "Não consegui entregar {pal}. Fale com um admin: entrega {entrega}."},
        {"anuncio", "{nome} recebeu {pal}!"},
        {"titulo", "Criador de Pals"},
    };
    const std::set<std::string> AVISO = {"canto", "janela", "nao"}, ANUNCIO = {"tela", "chat", "nao"};

    int64_t hoje() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
    double relogio() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    bool ler_arquivo(const std::filesystem::path& p, std::string& s)
    {
        std::ifstream f(p, std::ios::binary);
        std::ostringstream o;
        o << f.rdbuf();
        s = o.str();
        return static_cast<bool>(f);
    }
    bool uid_certo(std::string& u)
    {
        for (char& c : u)
            if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 32);
        return u.size() == 32 && u.find_first_not_of("0123456789ABCDEF") == std::string::npos;
    }
}

struct Opcoes // o config.json, com os valores de quem não mexeu
{
    std::string aviso = "canto", anuncio = "nao";
    bool avisar_espera = true, esperar_offline = true;
    int tentativas = 3;
    int64_t espera = 20, historico = 90 * 86400; // segundos; histórico 0 = sempre
    std::map<std::string, std::string> textos = TEXTOS;
};

struct Modelo { Json pal; std::string descricao, aviso, anuncio, resumo; };

struct Criador : alado::Modulo
{
    Opcoes o;
    Listas listas;
    std::map<std::string, Modelo> modelos;
    Livro livro;
    std::map<std::string, double> livre_em;       // uid online -> quando pode receber
    std::map<std::string, std::string> ja_disse;  // entrega -> o último motivo que o jogador leu
    std::map<std::string, double> descansa;       // entrega -> quando tentar de novo
    // A entrega que está sendo feita. Uma por vez: o jogo cria o Pal aos poucos
    struct Agora { std::string entrega; Pal pal; jogo::Punho punho; enum { nascendo, capturando, conferindo } fase = nascendo; double desde = 0; int ajustes = 0; };
    std::unique_ptr<Agora> agora;

    void iniciar() override
    {
        std::vector<std::string> ruim;
        o = ler_opcoes(config, ruim);
        for (const auto& r : ruim) aviso(r);
        const auto falta = jogo::iniciar();
        for (const auto& f : falta) erro("o jogo não tem mais " + f + ": nenhum Pal será entregue até sair uma versão nova deste módulo");
        std::error_code e;
        std::filesystem::create_directories(pasta() + "/dados", e);
        if (const std::string m = livro.carregar(pasta() + "/dados/entregas.json"); !m.empty()) erro("dados/entregas.json: " + m);
        livro.limpar(o.historico ? hoje() - o.historico : 0);
        for (const Entrega& x : livro.interrompidas())
        {
            livro.achar(x.id)->feita = hoje();
            contar(*livro.achar(x.id));
        }
        gravar();
        ler_arquivos();

        const std::string QUAL = R"("entrega":{"tipo":"texto","max":20,"padrao":""},"compra":{"tipo":"texto","max":100,"padrao":""})";
        acao("criador.entregar", R"({"descricao":"dá um Pal a um jogador: um modelo, um Pal montado na hora, ou um modelo com algo trocado. Entra na fila; veja como ficou em criador.entrega","parametros":{
            "jogador":{"tipo":"texto","max":64,"obrigatorio":true},"modelo":{"tipo":"texto","max":64,"padrao":""},"pal":{"tipo":"objeto"},"compra":{"tipo":"texto","max":100,"padrao":""},
            "aviso":{"tipo":"texto","valores":["","canto","janela","nao"],"padrao":""},"anuncio":{"tipo":"texto","valores":["","tela","chat","nao"],"padrao":""},"de":{"tipo":"texto","max":40,"padrao":""},"esperar_offline":{"tipo":"booleano"}}})",
             [this](const Json& d) { return entregar(d); });
        acao("criador.entrega", R"({"descricao":"como está uma entrega, pelo id dela ou pela compra","leitura":true,"parametros":{)" + QUAL + "}}", [this](const Json& d) { return uma(d); });
        acao("criador.entregas", R"({"descricao":"as entregas mais novas, de todos ou de um jogador","leitura":true,"parametros":{"jogador":{"tipo":"texto","max":64,"padrao":""},"estado":{"tipo":"texto","valores":["","fila","criando","entregue","parcial","falhou","conferir","cancelada"],"padrao":""},"quantas":{"tipo":"inteiro","min":1,"max":200,"padrao":50}}})",
             [this](const Json& d) { return varias(d); });
        acao("criador.cancelar", R"({"descricao":"tira da fila um Pal que ainda não foi entregue","parametros":{)" + QUAL + "}}", [this](const Json& d) { return cancelar(d); });
        acao("criador.repetir", R"({"descricao":"põe de novo na fila uma entrega que falhou, foi cancelada ou ficou para conferir","parametros":{)" + QUAL + "}}", [this](const Json& d) { return repetir(d); });
        acao("criador.modelos", R"({"descricao":"os Pals prontos da pasta modelos","leitura":true})", [this](const Json&) { return os_modelos(); });
        acao("criador.nomes", R"({"descricao":"procura espécies, passivas ou golpes, com id, português e inglês; sem texto, traz a lista inteira","leitura":true,"parametros":{"lista":{"tipo":"texto","valores":["pals","passivas","golpes"],"obrigatorio":true},"texto":{"tipo":"texto","max":64,"padrao":""}}})",
             [this](const Json& d) { return nomes(d["lista"], d["texto"]); });
        acao("criador.recarregar", R"({"descricao":"lê o config.json, as listas e a pasta modelos de novo, sem reiniciar","parametros":{"jogador":{"tipo":"jogador"}}})", [this](const Json& d) { return recarregar(d.value("jogador", "")); });
        acao("criador.montar", R"({"descricao":"o que o !darpal faz: lê o que foi digitado e entrega","api":false,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"pedido":{"tipo":"texto","max":400,"padrao":""}}})",
             [this](const Json& d) { return montar(d["jogador"], d["pedido"]); });
        acao("criador.abrir", R"({"descricao":"o que o !pals faz: abre a janela com os modelos, ou procura um nome","api":false,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","max":64,"padrao":""}}})",
             [this](const Json& d) { return abrir(d["jogador"], d["texto"]); });

        criar({{"nome", "darpal"}, {"ajuda", "dá um Pal: um modelo ou um montado na hora"}, {"quem", "admin"}, {"parametros", {"jogador:jogador", "pal..."}}, {"dados", {{"jogador", "{jogador}"}, {"pedido", "{pal}"}}}, {"acao", "criador.montar"}});
        criar({{"nome", "pals"}, {"ajuda", "os modelos de Pal e a fila; com um nome, procura Pal, passiva e golpe"}, {"quem", "admin"}, {"parametros", {"nome...="}}, {"dados", {{"jogador", "{eu}"}, {"texto", "{nome}"}}}, {"acao", "criador.abrir"}});
        criar({{"nome", "palcancelar"}, {"ajuda", "tira da fila um Pal ainda não entregue"}, {"quem", "admin"}, {"parametros", {"entrega"}}, {"acao", "criador.cancelar"}});
        criar({{"nome", "palrepetir"}, {"ajuda", "tenta de novo uma entrega que não chegou"}, {"quem", "admin"}, {"parametros", {"entrega"}}, {"acao", "criador.repetir"}});
        criar({{"nome", "palrecarregar"}, {"ajuda", "lê os arquivos dos Pals de novo"}, {"quem", "admin"}, {"acao", "criador.recarregar"}});

        ouvir("jogador.pronto", [this](const std::string&, const Json& d) { livre_em[d.value("uid", "")] = relogio() + static_cast<double>(o.espera); });
        ouvir("jogador.saiu", [this](const std::string&, const Json& d) { livre_em.erase(d.value("uid", "")); });
        for (const char* ev : {"jogador.morreu", "jogador.teleportou"}) // o corpo vai mudar
            ouvir(ev, [this](const std::string&, const Json& d) { if (const auto i = livre_em.find(d.value("uid", "")); i != livre_em.end()) i->second = relogio() + static_cast<double>(o.espera); });
        a_cada(1000, [this] { passo(); });
        info(quantos() + (livro.esperando() ? "; " + std::to_string(livro.esperando()) + " na fila" : ""));
    }

    void criar(const Json& c) const
    {
        const Resposta r = chamar("comandos.criar", c);
        if (!r.ok()) aviso("sem o comando " + c["nome"].get<std::string>() + ": " + r.corpo.value("mensagem", r.erro()));
    }
    void gravar() const
    {
        if (!livro.gravar()) erro("não consegui gravar dados/entregas.json: confira o espaço em disco e a permissão da pasta");
    }

    // --- Os arquivos ----------------------------------------------------------------------------------------------------

    std::string quantos() const { return std::to_string(modelos.size()) + (modelos.size() == 1 ? " modelo pronto" : " modelos prontos"); }

    static Opcoes ler_opcoes(const Json& c, std::vector<std::string>& ruim)
    {
        Opcoes o;
        const auto escolha = [&](const Json& v, const std::string& k, const std::set<std::string>& pode, std::string& onde) {
            if (v.is_string() && pode.count(v)) { onde = v; return; }
            std::string l;
            for (const auto& p : pode) l += (l.empty() ? "\"" : ", \"") + p + "\"";
            ruim.push_back("config.json: \"" + k + "\" é um destes: " + l);
        };
        const auto sim_nao = [&](const Json& v, const std::string& k, bool& onde) { v.is_boolean() ? void(onde = v) : ruim.push_back("config.json: \"" + k + "\" é true ou false, sem aspas"); };
        const auto numero = [&](const Json& v, const std::string& k, int min, int max, int& onde) {
            v.is_number_integer() && v.get<int64_t>() >= min && v.get<int64_t>() <= max ? void(onde = v) : ruim.push_back("config.json: \"" + k + "\" é um número inteiro de " + std::to_string(min) + " a " + std::to_string(max));
        };
        const auto tempo = [&](const Json& v, const std::string& k, int64_t min, int64_t max, const char* faixa, int64_t& onde) {
            int64_t s = 0;
            v.is_string() && ler_tempo(v, s) && s >= min && s <= max ? void(onde = s) : ruim.push_back("config.json: \"" + k + "\" é um tempo " + faixa + ", com o número colado na unidade (s, min, h ou d), como \"30min\" ou \"1d 12h\"");
        };
        for (const auto& [k, v] : c.items())
        {
            if (k == "aviso") escolha(v, k, AVISO, o.aviso);
            else if (k == "anuncio") escolha(v, k, ANUNCIO, o.anuncio);
            else if (k == "avisar_espera") sim_nao(v, k, o.avisar_espera);
            else if (k == "esperar_offline") sim_nao(v, k, o.esperar_offline);
            else if (k == "espera") tempo(v, k, 5, 600, "de \"5s\" a \"10min\"", o.espera);
            else if (k == "tentativas") numero(v, k, 1, 10, o.tentativas);
            else if (k == "historico" && v == "sempre") o.historico = 0;
            else if (k == "historico") tempo(v, k, 86400, 3650 * 86400LL, "de \"1d\" a \"3650d\", ou \"sempre\"", o.historico);
            else if (k == "textos" && v.is_object())
                for (const auto& [n, x] : v.items()) TEXTOS.count(n) && x.is_string() ? void(o.textos[n] = x) : ruim.push_back("config.json: textos." + n + " não existe ou não é texto; ignorei");
            else ruim.push_back("config.json: \"" + k + "\" não existe ou está errado; ignorei");
        }
        return o;
    }

    std::string ler_modelo(const std::string& conteudo, Modelo& m, bool& ativo) const
    {
        Json j;
        if (std::string e = ler_json(conteudo, j); !e.empty()) return e;
        m.pal = Json::object();
        for (const auto& [k, v] : j.items())
        {
            if (k == "descricao") { if (!v.is_string()) return "\"descricao\" é um texto entre aspas"; m.descricao = v; }
            else if (k == "ativo") { if (!v.is_boolean()) return "\"ativo\" é true ou false, sem aspas"; ativo = v; }
            else if (k == "aviso") { if (!v.is_string() || !AVISO.count(v)) return "\"aviso\" é \"canto\", \"janela\" ou \"nao\""; m.aviso = v; }
            else if (k == "anuncio") { if (!v.is_string() || !ANUNCIO.count(v)) return "\"anuncio\" é \"tela\", \"chat\" ou \"nao\""; m.anuncio = v; }
            else m.pal[k] = v;
        }
        Pal p;
        if (std::string e = ler_pal(m.pal, listas, p); !e.empty()) return e;
        m.resumo = descrever(p, listas);
        return {};
    }

    std::vector<std::string> ler_arquivos() // devolve o que há de errado, para mostrar a quem recarregou
    {
        std::vector<std::string> problemas;
        std::string t;
        for (const auto& [nome, lista] : {std::pair<const char*, Lista*>{"pals.txt", &listas.pals}, {"passivas.txt", &listas.passivas}, {"golpes.txt", &listas.golpes}})
        {
            Lista nova;
            if (ler_arquivo(pasta() + "/" + nome, t)) nova.ler(t);
            if (nova.quantos()) *lista = std::move(nova);
            else problemas.push_back(std::string(nome) + (lista->quantos() ? ": não consegui ler; continuo com a lista de antes" : ": não achei este arquivo na pasta do módulo; copie de novo o da Release"));
        }
        std::map<std::string, Modelo> novos;
        std::error_code e;
        std::vector<std::filesystem::path> arquivos;
        for (const auto& a : std::filesystem::directory_iterator(pasta() + "/modelos", e))
            if (a.path().extension() == ".json" && a.path().filename().string()[0] != '_') arquivos.push_back(a.path());
        if (e) problemas.push_back("não achei a pasta modelos");
        std::sort(arquivos.begin(), arquivos.end());
        for (const auto& a : arquivos)
        {
            const std::string nome = chave(a.stem().string());
            Modelo m;
            bool ativo = true;
            std::string conteudo, ruim;
            if (nome.empty() || nome.size() > 40 || nome.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos) ruim = "no nome do arquivo use só letras, números, _ e -";
            else if (listas.pals.achar(nome)) ruim = "esse nome já é de um Pal do jogo; use outro, como " + nome + "-forte.json";
            else if (std::filesystem::file_size(a, e) > 65536 || e || !ler_arquivo(a, conteudo)) ruim = "não consegui ler o arquivo, ou ele passa de 64 KB";
            else if (novos.count(nome)) ruim = "já existe um modelo com esse nome";
            else ruim = ler_modelo(conteudo, m, ativo);
            if (!ruim.empty()) problemas.push_back("modelos/" + a.filename().string() + " ficou de fora: " + ruim);
            else if (ativo) novos[nome] = std::move(m);
        }
        modelos = std::move(novos);
        for (const auto& p : problemas) aviso(p);
        return problemas;
    }

    Resposta recarregar(const std::string& uid)
    {
        std::vector<std::string> problemas;
        std::string t;
        // O core não aceita vírgula sobrando no config.json: na próxima partida o módulo ficaria desligado. Por isso aqui também não
        const Json c = ler_arquivo(pasta() + "/config.json", t) ? Json::parse(t, nullptr, false, true) : Json();
        if (c.is_object()) o = ler_opcoes(c, problemas);
        else
        {
            Json x;
            const std::string e = ler_json(t, x);
            problemas.push_back("config.json: " + (e.empty() ? std::string("há uma vírgula sobrando antes de } ou ]") : e) + ". Continuo com as opções de antes");
        }
        for (const auto& p : problemas) aviso(p);
        for (auto& p : ler_arquivos()) problemas.push_back(std::move(p));
        info(quantos());
        if (!problemas.empty() && !uid.empty())
        {
            t = quantos() + ". Confira:\n";
            for (const auto& p : problemas) t += "\n- " + p + "\n";
            janela(uid, t);
        }
        return alado::certo({{"modelos", modelos.size()}, {"problemas", problemas}, {"mensagem", quantos()}});
    }

    // --- Pedir ------------------------------------------------------------------------------------------------------------

    Resposta entregar(const Json& d)
    {
        std::string uid = d["jogador"];
        if (!uid_certo(uid)) return alado::falha(400, "uid_invalido", "\"jogador\" é o uid, com 32 letras e números; a pessoa vê o dela com !uid");
        const Json pal = d.contains("pal") && d["pal"].is_object() ? d["pal"] : Json::object();
        const std::string modelo = chave(d["modelo"]), compra = aparar(d["compra"]);
        const Json pedido = {{"uid", uid}, {"modelo", modelo}, {"pal", pal}};
        if (const Entrega* antes = livro.da_compra(compra))
        {
            if (antes->pedido != pedido) return alado::falha(409, "compra_repetida", "a compra " + compra + " já foi usada num pedido diferente");
            Json r = ver(*antes);
            r["repetido"] = true;
            return alado::certo(r);
        }
        if (!jogo::pronto()) return alado::falha(503, "jogo_mudou", "esta versão do Palworld mudou, e o módulo precisa ser atualizado");
        Entrega e;
        e.compra = compra, e.uid = uid, e.modelo = modelo, e.pedido = pedido, e.de = aparar(d["de"]), e.aviso = d["aviso"], e.anuncio = d["anuncio"], e.criada = hoje();
        Json junto = juntar(Json::object(), pal);
        if (!modelo.empty())
        {
            const auto m = modelos.find(modelo);
            if (m == modelos.end()) return alado::falha(404, "modelo_desconhecido", "não existe o modelo \"" + modelo + "\"" + (modelos.empty() ? "" : "; há: " + nomes_dos_modelos()));
            junto = juntar(m->second.pal, pal);
            if (e.aviso.empty()) e.aviso = m->second.aviso;
            if (e.anuncio.empty()) e.anuncio = m->second.anuncio;
        }
        else if (junto.empty()) return alado::falha(400, "pal_invalido", "diga o \"modelo\", ou o \"pal\" com pelo menos a \"especie\"");
        Pal p;
        if (const std::string m = ler_pal(junto, listas, p); !m.empty()) return alado::falha(400, "pal_invalido", m);
        const bool online = livre_em.count(uid);
        const bool espera = d.contains("esperar_offline") && d["esperar_offline"].is_boolean() ? d["esperar_offline"].get<bool>() : o.esperar_offline;
        if (!online && !espera) return alado::falha(409, "jogador_offline", "o jogador não está no servidor");
        if (livro.esperando() >= FILA_MAX) return alado::falha(409, "fila_cheia", "há " + std::to_string(FILA_MAX) + " entregas esperando; tente depois");
        if (online) e.nome = nome_de(uid);
        e.pal = junto, e.descricao = descrever(p, listas);
        if (!online) e.motivo = "offline";
        Entrega& nova = livro.nova(std::move(e));
        if (!livro.gravar()) // sem isso no disco, um reinício perderia a compra
        {
            livro.desfazer(nova.id);
            return alado::falha(503, "sem_gravar", "não consegui gravar dados/entregas.json; confira o disco");
        }
        info(nova.id + ": " + nova.descricao + " para " + quem(nova) + (compra.empty() ? "" : ", compra " + compra));
        Json r = ver(nova);
        r["repetido"] = false;
        r["mensagem"] = nova.descricao + " para " + quem(nova) + (online ? ": a caminho" : ": chega quando entrar no jogo") + " (" + nova.id + ")";
        return alado::certo(r);
    }

    Resposta montar(const std::string& uid, const std::string& texto)
    {
        std::map<std::string, std::string> n;
        for (const auto& [nome, m] : modelos) n[nome] = m.pal["especie"];
        Digitado x;
        if (const std::string e = ler_digitado(texto, n, listas, x); !e.empty()) return alado::falha(400, "pal_invalido", e);
        return entregar({{"jogador", uid}, {"modelo", x.modelo}, {"pal", x.pal}, {"compra", ""}, {"aviso", x.calado ? "nao" : ""}, {"anuncio", x.calado ? "nao" : ""}, {"de", ""}});
    }

    Entrega* a_pedida(const Json& d, Resposta& r)
    {
        const std::string id = chave(d["entrega"]), compra = aparar(d["compra"]);
        Entrega* e = !id.empty() ? livro.achar(id) : livro.da_compra(compra);
        if (!e) r = id.empty() && compra.empty() ? alado::falha(400, "falta_parametro", "diga a \"entrega\" ou a \"compra\"") : alado::falha(404, "entrega_desconhecida", "não achei a entrega " + (id.empty() ? compra : id));
        return e;
    }
    Resposta uma(const Json& d)
    {
        Resposta r;
        const Entrega* e = a_pedida(d, r);
        return e ? alado::certo(ver(*e)) : r;
    }
    Resposta varias(const Json& d)
    {
        std::string uid = d["jogador"];
        const std::string estado = d["estado"];
        if (!uid.empty() && !uid_certo(uid)) return alado::falha(400, "uid_invalido", "\"jogador\" é o uid, com 32 letras e números");
        Json l = Json::array();
        auto& t = livro.todas();
        for (auto i = t.rbegin(); i != t.rend() && l.size() < d["quantas"].get<size_t>(); ++i)
            if ((uid.empty() || i->second.uid == uid) && (estado.empty() || i->second.estado == estado)) l.push_back(ver(i->second));
        return alado::certo(l);
    }
    Resposta cancelar(const Json& d)
    {
        Resposta r;
        Entrega* e = a_pedida(d, r);
        if (!e) return r;
        if (e->estado != "fila") return alado::falha(409, "tarde_demais", "a entrega " + e->id + " não está mais na fila: " + e->estado);
        fim(*e, "cancelada", "cancelada antes de entregar");
        Json v = ver(*e);
        v["mensagem"] = e->id + " saiu da fila: " + e->descricao + " de " + quem(*e);
        return alado::certo(v);
    }

    // Só quando alguém pede: em "conferir" é uma pessoa que tem de olhar se o Pal já não chegou
    Resposta repetir(const Json& d)
    {
        Resposta r;
        Entrega* e = a_pedida(d, r);
        if (!e) return r;
        if (e->estado != "falhou" && e->estado != "conferir" && e->estado != "cancelada") return alado::falha(409, "nao_precisa", "a entrega " + e->id + " está assim: " + e->estado);
        Pal p;
        if (const std::string m = ler_pal(e->pal, listas, p); !m.empty()) return alado::falha(400, "pal_invalido", m);
        const Entrega antes = *e;
        e->estado = "fila", e->motivo.clear(), e->tentativas = 0, e->feita = 0;
        if (!livro.gravar())
        {
            *e = antes;
            return alado::falha(503, "sem_gravar", "não consegui gravar dados/entregas.json; confira o disco");
        }
        info(e->id + ": de volta na fila, a pedido");
        Json v = ver(*e);
        v["mensagem"] = e->id + " de volta na fila: " + e->descricao + " para " + quem(*e);
        return alado::certo(v);
    }

    Json ver(const Entrega& e) const
    {
        Json r = {{"entrega", e.id}, {"estado", e.estado}, {"uid", e.uid}, {"nome", e.nome}, {"descricao", e.descricao}, {"modelo", e.modelo}, {"compra", e.compra}, {"pal", e.pal}, {"criada", e.criada}};
        if (!e.motivo.empty()) r["motivo"] = e.motivo;
        if (e.feita) r["feita"] = e.feita;
        if (!e.onde.empty()) r["onde"] = e.onde, r["vaga"] = e.vaga, r["id_pal"] = e.id_pal;
        if (e.pagina) r["pagina"] = e.pagina;
        if (!e.faltou.empty()) r["faltou"] = e.faltou;
        return r;
    }

    // --- Consultar ----------------------------------------------------------------------------------------------------------

    std::string nomes_dos_modelos() const
    {
        std::string r;
        for (const auto& m : modelos)
        {
            if (r.size() > 300) return r + "...";
            r += (r.empty() ? "" : ", ") + m.first;
        }
        return r;
    }
    Resposta os_modelos() const
    {
        Json l = Json::array();
        for (const auto& [n, m] : modelos) l.push_back({{"modelo", n}, {"descricao", m.descricao}, {"resumo", m.resumo}, {"pal", m.pal}});
        return alado::certo(l);
    }
    Resposta nomes(const std::string& qual, const std::string& texto) const
    {
        const Lista& l = qual == "pals" ? listas.pals : qual == "passivas" ? listas.passivas : listas.golpes;
        const char* extra = qual == "pals" ? "trabalhos" : qual == "passivas" ? "nivel" : "quem";
        Json r = Json::array();
        for (const Linha* x : aparar(texto).empty() ? l.inteira() : l.buscar(texto, 200)) r.push_back({{"id", x->id}, {"nome", x->pt}, {"nome_en", x->en}, {extra, x->extra}});
        return alado::certo(r);
    }

    Resposta abrir(const std::string& uid, const std::string& texto)
    {
        std::string t;
        const auto cabe = [&](const std::string& linha) { return t.size() + linha.size() <= PAGINA ? t += linha, true : false; };
        if (!aparar(texto).empty())
        {
            for (const auto& [titulo, lista] : {std::pair<const char*, const Lista*>{"Pals", &listas.pals}, {"Passivas", &listas.passivas}, {"Golpes", &listas.golpes}})
            {
                const auto achados = lista->buscar(texto, 12);
                if (achados.empty()) continue;
                cabe((t.empty() ? "" : "\n") + std::string(titulo) + ":\n");
                for (const Linha* x : achados)
                    if (!cabe("- " + x->pt + (x->en == x->pt ? "" : " / " + x->en) + " (" + x->id + ")\n")) break;
            }
            if (t.empty()) return alado::falha(404, "nada", "não achei \"" + texto.substr(0, 40) + "\" nas listas");
        }
        else
        {
            for (const auto& [id, e] : livro.todas())
                if (!e.acabou() && t.size() < 400) t += (t.empty() ? "Na fila:\n" : "") + std::string("- ") + e.id + ": " + e.descricao + " para " + quem(e) + (e.motivo.empty() ? "" : " (" + explicar(e.motivo) + ")") + "\n";
            if (!t.empty()) t += "\n";
            size_t faltou = 0;
            t += modelos.empty() ? "Nenhum modelo na pasta modelos.\n" : "Modelos:\n";
            for (const auto& [n, m] : modelos)
                if (faltou || !cabe("- " + n + ": " + (m.descricao.empty() ? m.resumo : m.descricao) + "\n")) ++faltou;
            if (faltou) t += "e mais " + std::to_string(faltou) + " na pasta modelos\n";
        }
        const Resposta r = janela(uid, t);
        return r.ok() ? alado::certo({{"mensagem", ""}}) : r; // "" = só a janela
    }

    // --- Entregar -------------------------------------------------------------------------------------------------------------

    void passo()
    {
        if (agora) return continuar();
        if (!livro.esperando() || !jogo::pronto()) return;
        const double t = relogio();
        std::set<std::string> vistos; // um pedido de cada jogador por vez, na ordem
        for (auto& [n, e] : livro.todas())
        {
            if (e.estado != "fila" || !vistos.insert(e.uid).second) continue;
            const auto l = livre_em.find(e.uid);
            if (l == livre_em.end()) { e.motivo = "offline"; continue; }
            if (t < l->second) { e.motivo = "carregando"; continue; }
            if (const auto d = descansa.find(e.id); d != descansa.end() && t < d->second) continue;
            jogo::Lugar lugar;
            if (!jogo::lugar_de(objeto(e.uid, ALADO_CORPO), lugar))
            {
                const Json j = chamar("jogador.ver", {{"jogador", e.uid}}).dados();
                esperar(e, j.is_object() && j.value("montado", false) ? "montado" : "sem_corpo");
                continue;
            }
            if (!tem_vaga(e.uid)) { esperar(e, "caixa_cheia"); continue; }
            return comecar(e, lugar);
        }
    }

    bool tem_vaga(const std::string& uid) const
    {
        const Json time = chamar("jogador.time", {{"jogador", uid}}).dados();
        const Json pals = time.is_object() && time.contains("pals") ? time["pals"] : time;
        if (pals.is_array() && pals.size() < TIME) return true;
        const Json c = chamar("jogador.caixa", {{"jogador", uid}}).dados();
        if (!c.is_object()) return true; // não deu para saber: quem confere é a captura
        return c.value("pals_na_caixa", 0) < c.value("paginas", 0) * c.value("vagas_por_pagina", 0);
    }

    void esperar(Entrega& e, const std::string& motivo)
    {
        e.motivo = motivo;
        const std::string texto = motivo == "montado" ? "desmonte" : motivo == "caixa_cheia" ? "cheio" : "";
        if (texto.empty() || !o.avisar_espera || como(e.aviso, o.aviso) == "nao" || ja_disse[e.id] == motivo) return;
        ja_disse[e.id] = motivo;
        chamar("mensagem.avisar", {{"jogador", e.uid}, {"texto", dizer(texto, e)}});
    }

    void comecar(Entrega& e, const jogo::Lugar& lugar)
    {
        auto a = std::make_unique<Agora>();
        if (const std::string m = ler_pal(e.pal, listas, a->pal); !m.empty()) return fim(e, "falhou", m); // a lista mudou depois do pedido
        if (e.nome.empty()) e.nome = nome_de(e.uid);
        e.estado = "criando", e.motivo.clear(), ++e.tentativas;
        if (!livro.gravar()) // sem isso no disco, uma queda agora entregaria duas vezes
        {
            erro("não consegui gravar dados/entregas.json: a entrega " + e.id + " espera");
            e.estado = "fila", e.motivo = "sem_gravar", --e.tentativas;
            descansa[e.id] = relogio() + 60;
            return;
        }
        std::string motivo;
        a->entrega = e.id, a->desde = relogio();
        a->punho = jogo::criar(a->pal, lugar, motivo);
        if (!a->punho.objeto) return de_novo(e, motivo);
        agora = std::move(a);
    }

    // Não chegou, e temos certeza disso: volta para a fila, até acabarem as tentativas
    void de_novo(Entrega& e, const std::string& motivo)
    {
        agora.reset();
        if (e.tentativas >= o.tentativas) return fim(e, "falhou", motivo);
        aviso(e.id + ": " + motivo + "; tento de novo");
        e.estado = "fila", e.motivo = "tentando", descansa[e.id] = relogio() + DESCANSO_S;
        gravar();
    }

    void continuar()
    {
        Agora& a = *agora;
        Entrega& e = *livro.achar(a.entrega);
        const double passou = relogio() - a.desde;
        if (a.fase == Agora::nascendo)
        {
            if (!jogo::apareceu(a.punho))
            {
                if (passou < APARECER_S) return;
                jogo::remover(a.punho);
                return de_novo(e, "o jogo não criou esse Pal");
            }
            jogo::aplicar(a.punho, a.pal, false);
            // O corpo é pedido agora: neste meio tempo a pessoa pode ter saído, morrido ou montado
            if (!jogo::capturar(objeto(e.uid, ALADO_CORPO), a.punho))
            {
                jogo::remover(a.punho);
                --e.tentativas; // não foi defeito
                return de_novo(e, "o jogador saiu, montou ou morreu na hora");
            }
            a.fase = Agora::capturando, a.desde = relogio();
            return;
        }
        if (a.fase == Agora::capturando)
        {
            if (passou < CAPTURA_MIN_S) return;
            const std::string dono = jogo::dono(a.punho);
            if (dono == e.uid)
            {
                jogo::aplicar(a.punho, a.pal, true); // a captura refaz parte dos valores
                a.fase = Agora::conferindo, a.desde = relogio();
                return;
            }
            if (passou < CAPTURAR_S) return;
            if (jogo::existe(a.punho) && dono.empty() && jogo::remover(a.punho)) return de_novo(e, "o jogo não passou o Pal para o jogador");
            agora.reset();
            return fim(e, "conferir", "não consegui confirmar se o Pal chegou: veja o time e a caixa do jogador antes de mandar outro");
        }
        const auto falhas = jogo::conferir(a.punho, a.pal);
        if (!falhas.empty() && jogo::existe(a.punho) && ++a.ajustes < AJUSTES) return jogo::aplicar(a.punho, a.pal, true);
        for (const auto& f : falhas)
            e.faltou.push_back(f.campo + (f.id.empty() ? "" : ": " + (f.campo == "passivas" ? listas.passivas.nome(f.id) : f.campo == "golpes" ? listas.golpes.nome(f.id) : nome_do_trabalho(std::atoi(f.id.c_str())))));
        achar_no_jogador(e, a.punho);
        const std::string resultado = falhas.empty() ? "entregue" : "parcial";
        agora.reset();
        fim(e, resultado, falhas.empty() ? "" : "chegou, mas não ficou como pedido: " + juntar_textos(e.faltou));
    }

    void achar_no_jogador(Entrega& e, jogo::Punho& p) const
    {
        e.id_pal = p.id;
        const auto procurar = [&](const Json& pals) {
            for (const Json& x : pals.is_array() ? pals : Json::array())
                if (x.value("id", "") == p.id) return x.value("vaga", 0);
            return 0;
        };
        const Json time = chamar("jogador.time", {{"jogador", e.uid}}).dados();
        if ((e.vaga = procurar(time.is_object() && time.contains("pals") ? time["pals"] : time))) { e.onde = "time"; return; }
        const Json c = chamar("jogador.caixa", {{"jogador", e.uid}}).dados();
        const int por = c.is_object() ? c.value("vagas_por_pagina", 0) : 0, vaga = jogo::vaga(p);
        if (por <= 0 || vaga < 0) return;
        const Json pagina = chamar("jogador.caixa", {{"jogador", e.uid}, {"pagina", vaga / por + 1}}).dados();
        if (pagina.is_object() && pagina.contains("pals") && (e.vaga = procurar(pagina["pals"]))) e.onde = "caixa", e.pagina = vaga / por + 1;
    }

    void fim(Entrega& e, const std::string& estado, const std::string& motivo)
    {
        e.estado = estado, e.motivo = motivo, e.feita = hoje();
        ja_disse.erase(e.id), descansa.erase(e.id);
        gravar();
        contar(e);
        if (estado == "cancelada") return;
        const bool chegou = estado == "entregue" || estado == "parcial";
        if (const std::string c = como(e.aviso, o.aviso); c != "nao" && livre_em.count(e.uid))
        {
            const std::string t = dizer(chegou ? e.de.empty() ? "recebeu" : "recebeu_de" : "falhou", e);
            if (c == "janela") janela(e.uid, t);
            else if (!t.empty()) chamar("mensagem.avisar", {{"jogador", e.uid}, {"texto", t}});
        }
        if (const std::string c = como(e.anuncio, o.anuncio); chegou && c != "nao") chamar("mensagem.anunciar", {{"texto", dizer("anuncio", e)}, {"onde", c}});
    }

    // Log, registro e evento. O evento sai mesmo com o aviso do jogo desligado: quem escuta decide
    void contar(const Entrega& e)
    {
        const bool chegou = e.estado == "entregue" || e.estado == "parcial";
        const std::string t = e.id + ": " + e.descricao + " para " + quem(e) + ": " + e.estado + (e.onde.empty() ? "" : e.onde == "time" ? ", no time" : ", na caixa, página " + std::to_string(e.pagina)) + (e.motivo.empty() ? "" : " (" + e.motivo + ")");
        chegou && e.faltou.empty() ? info(t) : e.estado == "cancelada" ? info(t) : aviso(t);
        Json d = ver(e);
        d["de"] = e.de, d["aviso"] = como(e.aviso, o.aviso), d["anuncio"] = como(e.anuncio, o.anuncio);
        registrar("criador", d);
        emitir(chegou ? "criador.entregue" : e.estado == "cancelada" ? "criador.cancelado" : "criador.falhou", d);
    }

    // --- Textos ------------------------------------------------------------------------------------------------------------------

    static std::string como(const std::string& pedido, const std::string& geral) { return pedido.empty() ? geral : pedido; }
    static std::string quem(const Entrega& e) { return e.nome.empty() ? e.uid : e.nome; }
    static std::string juntar_textos(const std::vector<std::string>& v)
    {
        std::string r;
        for (const auto& x : v) r += (r.empty() ? "" : ", ") + x;
        return r;
    }
    static std::string explicar(const std::string& motivo)
    {
        static const std::map<std::string, std::string> M = {{"offline", "fora do jogo"}, {"carregando", "acabou de entrar"}, {"montado", "está montado"}, {"sem_corpo", "morto ou em viagem"},
                                                             {"caixa_cheia", "caixa cheia"}, {"tentando", "tentando de novo"}, {"sem_gravar", "sem espaço no disco do servidor"}};
        const auto i = M.find(motivo);
        return i == M.end() ? motivo : i->second;
    }
    std::string nome_de(const std::string& uid) const
    {
        const Json j = chamar("jogador.ver", {{"jogador", uid}}).dados();
        return j.is_object() ? j.value("nome", "") : "";
    }
    Resposta janela(const std::string& uid, const std::string& texto) const { return chamar("mensagem.janela", {{"jogador", uid}, {"titulo", o.textos.at("titulo")}, {"texto", texto}}); }
    std::string dizer(const std::string& qual, const Entrega& e) const
    {
        const auto trocar = [](std::string r, const std::map<std::string, std::string>& v) {
            for (size_t a = 0; (a = r.find('{', a)) != std::string::npos;)
            {
                const size_t b = r.find('}', a);
                const auto i = b == std::string::npos ? v.end() : v.find(r.substr(a + 1, b - a - 1));
                if (i == v.end()) { ++a; continue; }
                r.replace(a, b - a + 1, i->second);
                a += i->second.size();
            }
            return r;
        };
        std::map<std::string, std::string> v = {{"pal", e.descricao}, {"nome", e.nome}, {"de", e.de}, {"entrega", e.id}, {"pagina", std::to_string(e.pagina)}, {"vaga", std::to_string(e.vaga)}};
        v["onde"] = e.onde.empty() ? "" : trocar(o.textos.at(e.onde == "time" ? "no_time" : "na_caixa"), v);
        return aparar(trocar(o.textos.at(qual), v));
    }
};

ALADO_MODULO(Criador, "criador", "1.0.0", "comandos", "")
