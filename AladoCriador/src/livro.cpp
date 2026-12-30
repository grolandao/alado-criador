#include "livro.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>

namespace criador
{
    Json Entrega::json() const
    {
        return {{"entrega", id}, {"compra", compra}, {"uid", uid}, {"nome", nome}, {"modelo", modelo}, {"de", de}, {"aviso", aviso}, {"anuncio", anuncio}, {"descricao", descricao}, {"pedido", pedido}, {"pal", pal},
                {"estado", estado}, {"motivo", motivo}, {"tentativas", tentativas}, {"criada", criada}, {"feita", feita}, {"onde", onde}, {"id_pal", id_pal}, {"pagina", pagina}, {"vaga", vaga}, {"faltou", faltou}};
    }

    namespace
    {
        int64_t numero(const std::string& id) { return id.size() > 1 && id.size() < 16 && id[0] == 'p' && id.find_first_not_of("0123456789", 1) == std::string::npos ? std::stoll(id.substr(1)) : 0; }

        bool ler(const Json& j, Entrega& e)
        {
            if (!j.is_object()) return false;
            const auto t = [&](const char* k, std::string& onde) { if (j.contains(k) && j[k].is_string()) onde = j[k]; };
            const auto n = [&](const char* k, auto& onde) { if (j.contains(k) && j[k].is_number_integer()) onde = j[k].get<std::remove_reference_t<decltype(onde)>>(); };
            t("entrega", e.id), t("compra", e.compra), t("uid", e.uid), t("nome", e.nome), t("modelo", e.modelo), t("de", e.de), t("aviso", e.aviso), t("anuncio", e.anuncio), t("descricao", e.descricao);
            t("estado", e.estado), t("motivo", e.motivo), t("onde", e.onde), t("id_pal", e.id_pal);
            n("tentativas", e.tentativas), n("criada", e.criada), n("feita", e.feita), n("pagina", e.pagina), n("vaga", e.vaga);
            e.pedido = j.value("pedido", Json()), e.pal = j.value("pal", Json());
            if (j.contains("faltou") && j["faltou"].is_array())
                for (const Json& x : j["faltou"])
                    if (x.is_string()) e.faltou.push_back(x);
            return numero(e.id) > 0 && !e.uid.empty();
        }
    }

    std::string Livro::carregar(const std::string& arquivo)
    {
        arquivo_ = arquivo;
        std::ifstream f(arquivo);
        if (!f) return {};
        const Json j = Json::parse(f, nullptr, false);
        if (!j.is_object() || !j.contains("entregas") || !j["entregas"].is_array())
        {
            const std::string copia = arquivo + ".estragado";
            std::rename(arquivo.c_str(), copia.c_str()); // não perde o que dá para recuperar à mão
            // Os números não podem recomeçar: a loja guarda "p12"
            proxima_ = 100000;
            return "arquivo estragado, guardei em " + copia + ". As entregas que esperavam estão nele, e as compras antigas não são mais reconhecidas";
        }
        if (j.contains("proxima") && j["proxima"].is_number_integer()) proxima_ = std::max<int64_t>(1, j["proxima"]);
        for (const Json& x : j["entregas"])
        {
            Entrega e;
            if (!ler(x, e)) continue;
            const int64_t n = numero(e.id);
            proxima_ = std::max(proxima_, n + 1);
            entregas_[n] = std::move(e);
        }
        return {};
    }

    bool Livro::gravar() const
    {
        Json l = Json::array();
        for (const auto& [n, e] : entregas_) l.push_back(e.json());
        const std::string novo = arquivo_ + ".novo";
        {
            std::ofstream f(novo, std::ios::trunc);
            f << Json{{"proxima", proxima_}, {"entregas", l}}.dump(1, ' ', false, Json::error_handler_t::replace) << "\n";
            f.flush();
            if (!f) return false;
        }
        return std::rename(novo.c_str(), arquivo_.c_str()) == 0;
    }

    Entrega& Livro::nova(Entrega e)
    {
        const int64_t n = proxima_++;
        e.id = "p" + std::to_string(n);
        return entregas_[n] = std::move(e);
    }

    void Livro::desfazer(const std::string& id) { entregas_.erase(numero(id)); }

    Entrega* Livro::achar(const std::string& id)
    {
        const auto i = entregas_.find(numero(id));
        return i == entregas_.end() ? nullptr : &i->second;
    }

    Entrega* Livro::da_compra(const std::string& compra)
    {
        if (!compra.empty())
            for (auto& [n, e] : entregas_)
                if (e.compra == compra) return &e;
        return nullptr;
    }

    size_t Livro::esperando() const
    {
        return static_cast<size_t>(std::count_if(entregas_.begin(), entregas_.end(), [](const auto& x) { return !x.second.acabou(); }));
    }

    std::vector<Entrega> Livro::interrompidas()
    {
        std::vector<Entrega> r;
        for (auto& [n, e] : entregas_)
            if (e.estado == "criando")
            {
                e.estado = "conferir", e.motivo = "o servidor parou no meio da entrega: veja se o Pal chegou antes de mandar outro";
                r.push_back(e);
            }
        return r;
    }

    void Livro::limpar(int64_t antes_de)
    {
        std::erase_if(entregas_, [&](const auto& x) { return x.second.acabou() && x.second.feita < antes_de; });
    }
}
