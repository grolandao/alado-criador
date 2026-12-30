// O que o módulo faz dentro do jogo. É o único arquivo (com jogo.cpp) que usa a API do Unreal: os testes trocam jogo.cpp por um de mentira.
// Tudo aqui roda na thread do jogo.
#pragma once

#include <string>
#include <vector>

#include "pal.hpp"

namespace criador::jogo
{
    // O Pal já criado. O ponteiro só vale enquanto o id bate: o jogo pode apagar o objeto entre uma chamada e outra
    struct Punho { void* objeto = nullptr; std::string id; };
    struct Lugar { double x = 0, y = 0, z = 0; };
    struct Falha { std::string campo, id; }; // o que não ficou como pedido: "passivas" e o id dela

    std::vector<std::string> iniciar(); // o que o jogo não tem mais; vazio = tudo certo
    bool pronto();
    // false = sem corpo (morto, em viagem) ou montado
    bool lugar_de(void* corpo, Lugar& l);
    Punho criar(const Pal& p, const Lugar& l, std::string& motivo); // selvagem, perto do lugar
    bool apareceu(Punho& p);
    // Os golpes só depois da captura: é nela que o jogo monta a lista dos que o Pal sabe
    void aplicar(Punho& p, const Pal& pal, bool golpes);
    std::vector<Falha> conferir(Punho& p, const Pal& pal); // só lê. Espere um pouco depois de aplicar: o jogo refaz algumas coisas
    bool capturar(void* corpo, Punho& p);
    bool existe(Punho& p);      // os dados dele, mesmo sem corpo no mundo
    std::string dono(Punho& p); // uid, ou vazio se ainda é selvagem
    int vaga(Punho& p);         // posição no time ou na caixa, começando em 0; -1 = não sei
    bool remover(Punho& p);     // só se ainda for selvagem
}
