// As entregas: as que esperam, a que está sendo feita e as que já foram. Gravadas em dados/entregas.json.
// É ele que garante que uma compra não vira dois Pals.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace criador
{
    using Json = nlohmann::json;

    // fila: espera o jogador poder receber. criando: já mexeu no jogo. entregue. parcial: chegou, mas algo não ficou como pedido.
    // falhou: não chegou. conferir: o servidor parou no meio, e só olhando se sabe. cancelada
    struct Entrega
    {
        std::string id, compra, uid, nome, modelo, de, aviso, anuncio, descricao;
        Json pedido, pal; // como veio, para reconhecer a mesma compra; e já resolvido, com ids do jogo
        std::string estado = "fila", motivo;
        int tentativas = 0;
        int64_t criada = 0, feita = 0;
        std::string onde, id_pal; // time ou caixa
        int pagina = 0, vaga = 0;
        std::vector<std::string> faltou;

        bool acabou() const { return estado != "fila" && estado != "criando"; }
        Json json() const;
    };

    class Livro
    {
      public:
        std::string carregar(const std::string& arquivo); // devolve um aviso, ou vazio
        bool gravar() const;
        Entrega& nova(Entrega e);
        void desfazer(const std::string& id); // a que acabou de entrar e não deu para gravar
        Entrega* achar(const std::string& id);
        Entrega* da_compra(const std::string& compra);
        std::map<int64_t, Entrega>& todas() { return entregas_; }
        size_t esperando() const;
        // As que estavam sendo feitas quando o servidor parou passam para "conferir"
        std::vector<Entrega> interrompidas();
        void limpar(int64_t antes_de); // as que acabaram antes disso
      private:
        std::string arquivo_;
        int64_t proxima_ = 1;
        std::map<int64_t, Entrega> entregas_;
    };
}
