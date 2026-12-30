// pals.txt, passivas.txt e golpes.txt: id | português | inglês | (nível, ou quem pode usar)
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace criador
{
    struct Linha { std::string id, pt, en, extra; };

    class Lista
    {
      public:
        void ler(const std::string& conteudo);
        size_t quantos() const { return linhas_.size(); }
        // Todas com aquele id ou nome: golpe de espécies diferentes repete o nome
        std::vector<const Linha*> todas(const std::string& escrito) const;
        const Linha* achar(const std::string& escrito) const;  // no chat: id ou nome
        const Linha* por_id(const std::string& id) const;      // nos arquivos e na API: só o id, igual
        std::string nome(const std::string& id) const; // em português
        std::vector<const Linha*> buscar(const std::string& parte, size_t quantas) const;
        std::vector<const Linha*> inteira() const;
        std::string parecidos(const std::string& escrito, bool ids) const; // "; parecidos: ..." ou vazio
        size_t maior_nome() const { return palavras_; }          // em palavras

      private:
        std::vector<Linha> linhas_;
        std::unordered_map<std::string, std::vector<size_t>> chaves_;
        size_t palavras_ = 1;
    };

    struct Listas
    {
        Lista pals, passivas, golpes;
        // Quem pode usar o golpe: "todos" ou espécies separadas por vírgula
        static bool pode(const Linha& golpe, const std::string& especie);
    };

    std::string chave(const std::string& s); // minúsculas, sem acento, um espaço só
}
