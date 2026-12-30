#include "../AladoCriador/src/jogo.hpp"
#include "jogo_falso.hpp"

namespace criador::jogo
{
    namespace
    {
        JogoFalso& J() { return *jogo_falso(); }
        PalFalso* de(Punho& p)
        {
            for (auto& x : J().pals)
                if (x.id == p.id) return &x;
            return nullptr;
        }
    }
    std::vector<std::string> iniciar() { return J().pronto ? std::vector<std::string>() : std::vector<std::string>{"PalUtility"}; }
    bool pronto() { return J().pronto; }
    bool lugar_de(void* corpo, Lugar&) { return corpo && !J().montado; }
    Punho criar(const Pal& p, const Lugar&, std::string& motivo)
    {
        if (!J().cria) return motivo = "o jogo não criou esse Pal", Punho{};
        J().criados.push_back(p.id_no_jogo() + " " + std::to_string(p.nivel));
        PalFalso x;
        x.id = "PAL" + std::to_string(J().pals.size() + 1);
        J().pals.push_back(x);
        return {&J(), x.id};
    }
    bool apareceu(Punho& p) { PalFalso* x = de(p); return x && J().aparece && ++x->passos > 0 && x->no_mundo; }
    void aplicar(Punho& p, const Pal&, bool golpes) { PalFalso* x = de(p); ++x->aplicado, x->golpes = golpes; }
    std::vector<Falha> conferir(Punho&, const Pal&)
    {
        if (!J().nunca.empty()) return {{J().nunca, J().nunca == "passivas" ? "Legend" : J().nunca == "trabalho" ? "8" : ""}};
        if (J().teimosia > 0) return --J().teimosia, std::vector<Falha>{{"golpes", "Apocalypse"}};
        return {};
    }
    bool capturar(void* corpo, Punho& p)
    {
        if (!corpo || J().montado) return false;
        PalFalso* x = de(p);
        x->no_mundo = false;
        if (J().captura) J().capturou(*x);
        else x->no_mundo = true;
        return true;
    }
    bool existe(Punho& p) { return de(p) != nullptr; }
    std::string dono(Punho& p) { return de(p)->dono; }
    int vaga(Punho& p) { return de(p)->vaga; }
    bool remover(Punho& p)
    {
        PalFalso* x = de(p);
        if (!x || !x->dono.empty() || !x->no_mundo) return false;
        std::erase_if(J().pals, [&](const PalFalso& y) { return &y == x; });
        return true;
    }
}
