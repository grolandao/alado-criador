#include "listas.hpp"

#include <algorithm>
#include <sstream>

#include "texto.hpp"

namespace criador
{
    namespace
    {
        // Quantas letras trocar, pôr ou tirar para um virar o outro
        size_t distancia(const std::string& a, const std::string& b)
        {
            std::vector<size_t> l(b.size() + 1);
            for (size_t j = 0; j <= b.size(); ++j) l[j] = j;
            for (size_t i = 1; i <= a.size(); ++i)
            {
                size_t canto = l[0];
                l[0] = i;
                for (size_t j = 1; j <= b.size(); ++j)
                {
                    const size_t cima = l[j];
                    l[j] = std::min({l[j] + 1, l[j - 1] + 1, canto + (a[i - 1] != b[j - 1])});
                    canto = cima;
                }
            }
            return l[b.size()];
        }
    }

    std::string chave(const std::string& s)
    {
        std::string t = simples(s), r, p;
        for (size_t i = 0; (i = t.find("\u2019", i)) != std::string::npos;) t.replace(i, 3, "'"); // o jogo escreve ’, ninguém digita isso
        std::istringstream l(t);
        while (l >> p) r += (r.empty() ? "" : " ") + p;
        return r;
    }

    void Lista::ler(const std::string& conteudo)
    {
        *this = {};
        std::istringstream f(conteudo);
        std::string l;
        while (std::getline(f, l))
        {
            if (l.empty() || l[0] == '#') continue;
            std::vector<std::string> c;
            for (size_t i = 0; i <= l.size();)
            {
                const size_t b = std::min(l.find('|', i), l.size());
                c.push_back(aparar(l.substr(i, b - i)));
                i = b + 1;
            }
            // O id vira nome dentro do jogo: só o que o jogo usa em ids
            if (c.size() < 3 || c[0].empty() || c[0].size() > 64 || c[0].find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos) continue;
            Linha x{c[0], c[1].empty() ? c[0] : c[1], c[2].empty() ? c[0] : c[2], c.size() > 3 ? c[3] : ""};
            const size_t n = linhas_.size();
            for (const std::string& k : {chave(x.id), chave(x.pt), chave(x.en)})
            {
                auto& v = chaves_[k];
                if (v.empty() || v.back() != n) v.push_back(n);
                palavras_ = std::max<size_t>(palavras_, static_cast<size_t>(std::count(k.begin(), k.end(), ' ')) + 1);
            }
            linhas_.push_back(std::move(x));
        }
    }

    std::vector<const Linha*> Lista::todas(const std::string& escrito) const
    {
        std::vector<const Linha*> r;
        if (const auto i = chaves_.find(chave(escrito)); i != chaves_.end())
            for (const size_t n : i->second) r.push_back(&linhas_[n]);
        // O id exato ganha: o nome de um pode ser o id de outro
        const std::string c = chave(escrito);
        for (const Linha* x : r)
            if (chave(x->id) == c) return {x};
        return r;
    }

    const Linha* Lista::achar(const std::string& escrito) const
    {
        const auto r = todas(escrito);
        return r.empty() ? nullptr : r[0];
    }

    const Linha* Lista::por_id(const std::string& id) const
    {
        const Linha* x = achar(id);
        return x && x->id == id ? x : nullptr;
    }

    std::string Lista::nome(const std::string& id) const
    {
        const Linha* x = achar(id);
        return x ? x->pt : id;
    }

    std::vector<const Linha*> Lista::buscar(const std::string& parte, size_t quantas) const
    {
        const std::string c = chave(parte);
        std::vector<const Linha*> r;
        for (const Linha& x : linhas_)
            if (r.size() < quantas && !c.empty() && (chave(x.pt).find(c) != std::string::npos || chave(x.en).find(c) != std::string::npos || chave(x.id).find(c) != std::string::npos)) r.push_back(&x);
        return r;
    }

    std::vector<const Linha*> Lista::inteira() const
    {
        std::vector<const Linha*> r;
        for (const Linha& x : linhas_) r.push_back(&x);
        return r;
    }

    std::string Lista::parecidos(const std::string& escrito, bool ids) const
    {
        const std::string c = chave(escrito);
        std::vector<std::pair<size_t, size_t>> notas; // nota (menor = melhor), linha
        for (size_t i = 0; i < linhas_.size() && c.size() > 1 && c.size() < 64; ++i)
        {
            size_t melhor = 1000;
            for (const std::string& n : {chave(linhas_[i].id), chave(linhas_[i].pt), chave(linhas_[i].en)})
            {
                const size_t d = distancia(c, n);
                if (d <= std::max<size_t>(2, c.size() / 4)) melhor = std::min(melhor, d);
                else if (c.size() > 3 && n.find(c) != std::string::npos) melhor = std::min(melhor, 100 + n.size() - c.size());
            }
            if (melhor < 1000) notas.push_back({melhor, i});
        }
        std::stable_sort(notas.begin(), notas.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::string r;
        for (size_t i = 0; i < notas.size() && i < 3; ++i) 
        {
            const Linha& x = linhas_[notas[i].second];
            r += (i ? ", " : "; parecidos: ") + (ids ? "\"" + x.id + "\"" + (x.pt == x.id ? "" : " (" + x.pt + ")") : x.pt);
        }
        return r;
    }

    bool Listas::pode(const Linha& golpe, const std::string& especie)
    {
        if (golpe.extra.empty() || golpe.extra == "todos") return true;
        return (", " + golpe.extra + ",").find(", " + especie + ",") != std::string::npos;
    }
}
