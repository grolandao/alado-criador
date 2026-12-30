// O jogo de mentira: jogo_falso.cpp entra no modulo.so no lugar de jogo.cpp e pergunta tudo ao teste, por esta tabela.
#pragma once

#include <string>
#include <vector>

struct PalFalso
{
    std::string id, dono;  // InstanceId; uid
    int passos = 0;        // quantas vezes o módulo olhou
    bool no_mundo = true, golpes = false;
    int aplicado = 0, vaga = -1;
};
struct JogoFalso
{
    bool pronto = true, montado = false, cria = true, aparece = true, captura = true;
    int teimosia = 0;                   // quantas vezes o jogo desfaz o que foi escrito
    std::string nunca;                  // o campo que nunca fica
    std::vector<PalFalso> pals;
    std::vector<std::string> criados;   // CharacterID nível
    void (*capturou)(PalFalso&) = nullptr; // o teste põe no time ou na caixa
};
extern "C" JogoFalso* jogo_falso();
