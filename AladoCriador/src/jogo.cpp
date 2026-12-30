// O jogo não tem uma função "dê este Pal". O caminho é o de uma captura: cria um selvagem ao lado do jogador, escreve os valores,
// e chama o que o jogo chama quando a esfera acerta. Assim quem põe no time ou na caixa é o próprio jogo.
//
// Em C++ um ponteiro errado derruba o servidor. Por isso: posição de campo só pelo nome, perguntada ao jogo na partida e com o tamanho
// conferido; vivo() em todo ponteiro lido; e nada escrito se alguma peça mudou numa atualização.
#include "jogo.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>

#include <Unreal/Core/HAL/UnrealMemory.hpp>
#include <Unreal/CoreUObject/UObject/Class.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/FString.hpp>
#include <Unreal/NameTypes.hpp>
#include <Unreal/Property/FBoolProperty.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/UFunctionStructs.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/UObjectArray.hpp>
#include <Unreal/UObjectGlobals.hpp>

namespace criador::jogo
{
    using RC::Unreal::FBoolProperty;
    using RC::Unreal::FMemory;
    using RC::Unreal::FName;
    using RC::Unreal::UClass;
    using RC::Unreal::UFunction;
    using RC::Unreal::UObject;
    using RC::Unreal::UStruct;

    namespace
    {
        struct Guid { uint32_t a, b, c, d; };
        struct Lista16 { uint8_t* dados; int32_t quantos, cabem; }; // TArray e FString (quantos inclui o zero do fim)

        struct O
        {
            UObject* util;
            UClass *pal, *jogador;
            RC::Unreal::UEnum* golpe_enum;
            FBoolProperty* incapturavel;
            UFunction *gerente, *criar, *ator, *parametro, *lugar, *destruir, *capturar, *por_passiva, *tirar_passiva, *por_trabalho, *ver_trabalho, *limpar_golpes, *por_golpe,
                *encher, *avisar, *tipo;
            int32_t g_ctx, g_volta, controle, c_info, c_volta, i_controle, i_especie, i_nivel, i_lugar, i_tamanho, a_volta, p_volta, l_volta, x_jogador, x_pal, pp_nome, tp_nome,
                pt_qual, pt_soma, vt_qual, vt_volta, pg_golpe, t_tipo, salvo, espelho, estatico, punho_id;
            // PalIndividualCharacterSaveParameter
            int32_t nivel, sexo, estrelas, estrelas_exp, a_vida, a_ataque, a_defesa, a_trabalho, apelido, apelido_filtrado, raro, desperto, t_vida, t_corpo, t_tiro, t_defesa, passivas, golpes,
                aprendidos, dono, vaga;
        } o{};
        bool g_pronto = false;
        std::map<std::string, uint16_t> g_golpes; // id -> valor do enum

        bool vivo(UObject* x)
        {
            using RC::Unreal::FUObjectArray;
            if (!x) return false;
            const int32_t i = x->GetInternalIndex();
            if (i < 0 || i >= FUObjectArray::GetNumElements()) return false;
            auto* item = FUObjectArray::IndexToObject(i);
            return item && item->GetUObject() == x && FUObjectArray::IsValid(item, false);
        }
        template <typename T>
        T* campo(void* base, int32_t pos) { return base && pos >= 0 ? reinterpret_cast<T*>(static_cast<uint8_t*>(base) + pos) : nullptr; }
        UObject* objeto_em(void* base, int32_t pos)
        {
            UObject** p = campo<UObject*>(base, pos);
            return p && vivo(*p) ? *p : nullptr;
        }
        template <typename T>
        T* achar(const char16_t* caminho) { return RC::Unreal::UObjectGlobals::StaticFindObject<T*>(nullptr, nullptr, caminho); }
        // Só ASCII: é para ids do jogo e nomes de funções
        std::string estreito(const std::u16string& s) { return {s.begin(), s.end()}; }
        FName nome(const std::string& s) { return FName(std::u16string(s.begin(), s.end()).c_str(), RC::Unreal::FNAME_Add); }
        std::string texto(const Guid* g)
        {
            if (!g || !(g->a | g->b | g->c | g->d)) return {};
            char t[33];
            std::snprintf(t, sizeof(t), "%08X%08X%08X%08X", g->a, g->b, g->c, g->d);
            return t;
        }
        std::u16string utf16(const std::string& s)
        {
            std::u16string r;
            for (size_t i = 0; i < s.size();)
            {
                const auto c = static_cast<unsigned char>(s[i]);
                const int n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
                if (!n || i + static_cast<size_t>(n) > s.size()) { ++i; continue; }
                uint32_t v = n == 1 ? c : c & (0xFF >> (n + 1));
                for (int k = 1; k < n; ++k) v = v << 6 | (static_cast<unsigned char>(s[i + static_cast<size_t>(k)]) & 0x3F);
                i += static_cast<size_t>(n);
                if (v >= 0x10000) r += static_cast<char16_t>(0xD800 + ((v - 0x10000) >> 10)), r += static_cast<char16_t>(0xDC00 + ((v - 0x10000) & 0x3FF));
                else r += static_cast<char16_t>(v);
            }
            return r;
        }

        // Os parâmetros de uma função do jogo, zerados. Só chama se tudo foi achado e coube
        class Chamar
        {
          public:
            explicit Chamar(UFunction* f) : f_(f), ok_(f && f->GetStructureSize() >= 0 && f->GetStructureSize() <= static_cast<int32_t>(sizeof(b_))) {}
            template <typename T>
            Chamar& por(int32_t pos, const T& v)
            {
                if (!ok_ || pos < 0 || pos + static_cast<int32_t>(sizeof(T)) > f_->GetStructureSize()) ok_ = false;
                else std::memcpy(b_ + pos, &v, sizeof(T));
                return *this;
            }
            bool em(UObject* x)
            {
                if (!ok_ || !vivo(x)) return false;
                x->ProcessEvent(f_, b_);
                return true;
            }
            template <typename T>
            T volta(int32_t pos) const
            {
                T v{};
                if (pos >= 0 && pos + sizeof(T) <= sizeof(b_)) std::memcpy(&v, b_ + pos, sizeof(T));
                return v;
            }

          private:
            UFunction* f_;
            bool ok_;
            alignas(16) uint8_t b_[256] = {};
        };

        // O GameState dura a partida inteira. Procurar custa caro: guarda e confere antes de usar
        UObject* mundo()
        {
            static UObject* g = nullptr;
            if (!vivo(g)) g = RC::Unreal::UObjectGlobals::FindFirstOf(STR("PalGameStateInGame"));
            return vivo(g) ? g : nullptr;
        }

        UObject* punho(Punho& p)
        {
            auto* h = static_cast<UObject*>(p.objeto);
            if (!vivo(h)) return nullptr;
            const std::string id = texto(campo<Guid>(h, o.punho_id));
            if (p.id.empty()) p.id = id;
            return id == p.id ? h : nullptr;
        }
        UObject* ator(Punho& p)
        {
            Chamar c(o.ator);
            UObject* a = c.em(punho(p)) ? c.volta<UObject*>(o.a_volta) : nullptr;
            return vivo(a) && a->IsA(o.pal) ? a : nullptr;
        }
        UObject* parametro(Punho& p)
        {
            Chamar c(o.parametro);
            UObject* a = c.em(punho(p)) ? c.volta<UObject*>(o.p_volta) : nullptr;
            return vivo(a) ? a : nullptr;
        }

        template <typename T>
        void escrever(uint8_t* s, int32_t pos, T v) { *campo<T>(s, pos) = v; }
        // Troca o conteúdo de um TArray ou FString. A memória é a do jogo: ele mesmo libera depois
        bool trocar(uint8_t* s, int32_t pos, const void* dados, int32_t quantos, size_t cada)
        {
            auto* l = campo<Lista16>(s, pos);
            void* novo = FMemory::Malloc(static_cast<size_t>(quantos) * cada, 8);
            if (!novo) return false;
            std::memcpy(novo, dados, static_cast<size_t>(quantos) * cada);
            if (l->dados) FMemory::Free(l->dados);
            *l = {static_cast<uint8_t*>(novo), quantos, quantos};
            return true;
        }
        void escrever_campos(uint8_t* s, const Pal& p)
        {
            const auto b = [&](int32_t pos, int v) { escrever<uint8_t>(s, pos, static_cast<uint8_t>(v)); };
            b(o.estrelas, p.estrelas + 1); // o jogo guarda de 1 a 5
            escrever<uint16_t>(s, o.estrelas_exp, 0);
            b(o.a_vida, p.a_vida), b(o.a_ataque, p.a_ataque), b(o.a_defesa, p.a_defesa), b(o.a_trabalho, p.a_trabalho);
            if (p.t_vida >= 0) b(o.t_vida, p.t_vida);
            if (p.t_ataque >= 0) b(o.t_corpo, p.t_ataque), b(o.t_tiro, p.t_ataque);
            if (p.t_defesa >= 0) b(o.t_defesa, p.t_defesa);
            if (p.sexo) b(o.sexo, p.sexo);
            if (p.raro) b(o.raro, 1);
            if (p.desperto) b(o.desperto, 1);
            if (!p.apelido.empty())
            {
                const std::u16string t = utf16(p.apelido);
                for (const int32_t pos : {o.apelido, o.apelido_filtrado}) trocar(s, pos, t.c_str(), static_cast<int32_t>(t.size()) + 1, sizeof(char16_t));
            }
        }

        template <typename T>
        std::vector<T> ler_lista(uint8_t* s, int32_t pos)
        {
            const auto* l = campo<Lista16>(s, pos);
            if (!l || !l->dados || l->quantos <= 0 || l->quantos > 256) return {};
            const auto* d = reinterpret_cast<const T*>(l->dados);
            return {d, d + l->quantos};
        }
        template <typename T>
        bool tem(const std::vector<T>& v, const T& x)
        {
            for (const T& y : v)
                if (y == x) return true;
            return false;
        }

        void aplicar_passivas(UObject* param, uint8_t* s, const Pal& p)
        {
            for (const FName& n : ler_lista<FName>(s, o.passivas)) Chamar(o.tirar_passiva).por(o.tp_nome, n).em(param);
            for (const auto& id : p.passivas) Chamar(o.por_passiva).por(o.pp_nome, nome(id)).em(param);
        }

        void aplicar_golpes(UObject* param, uint8_t* s, const Pal& p)
        {
            std::vector<uint16_t> quer;
            for (const auto& id : p.golpes)
                if (const auto g = g_golpes.find(id); g != g_golpes.end()) quer.push_back(g->second);
            if (quer.empty()) return;
            // Primeiro entra na lista dos que ele sabe: sem isso o jogador não consegue pôr o golpe de volta depois de trocar
            auto sabe = ler_lista<uint16_t>(s, o.aprendidos);
            const size_t antes = sabe.size();
            for (const uint16_t v : quer)
                if (!tem(sabe, v)) sabe.push_back(v);
            if (sabe.size() != antes) trocar(s, o.aprendidos, sabe.data(), static_cast<int32_t>(sabe.size()), sizeof(uint16_t));
            Chamar(o.limpar_golpes).em(param);
            for (const uint16_t v : quer) Chamar(o.por_golpe).por(o.pg_golpe, v).em(param);
        }

        int ver_trabalho(UObject* param, int qual)
        {
            Chamar c(o.ver_trabalho);
            return c.por(o.vt_qual, static_cast<uint8_t>(qual)).em(param) ? c.volta<int32_t>(o.vt_volta) : 0;
        }
        std::vector<std::pair<int, int>> trabalhos(UObject* param, const Pal& p)
        {
            auto quer = p.trabalhos;
            if (p.trabalho_todos > 0)
                for (int i = 1; i <= 13; ++i)
                    if (ver_trabalho(param, i) > 0) quer.push_back({i, p.trabalho_todos});
            return quer;
        }
        void aplicar_trabalhos(UObject* param, const Pal& p)
        {
            for (const auto& [qual, alvo] : trabalhos(param, p))
                if (const int tem_agora = ver_trabalho(param, qual); tem_agora < alvo)
                    Chamar(o.por_trabalho).por(o.pt_qual, static_cast<uint8_t>(qual)).por(o.pt_soma, static_cast<int32_t>(alvo - tem_agora)).em(param);
        }
    }

    std::vector<std::string> iniciar()
    {
        std::vector<std::string> falta;
        const auto classe = [&](const char16_t* c) {
            auto* r = achar<UClass>(c);
            if (!r) falta.push_back(estreito(c));
            return r;
        };
        const auto estrutura = [&](const char16_t* c) {
            auto* r = achar<UStruct>(c);
            if (!r) falta.push_back(estreito(c));
            return r;
        };
        const auto fn = [&](const char16_t* c) {
            auto* r = achar<UFunction>(c);
            if (!r) falta.push_back(estreito(c));
            return r;
        };
        // tamanho: o que este código lê ou escreve ali
        const auto pos = [&](UStruct* d, const char16_t* n, size_t tamanho) {
            auto* p = d ? d->GetPropertyByNameInChain(n) : nullptr;
            if (p && p->GetSize() == static_cast<int32_t>(tamanho)) return p->GetOffset_Internal();
            falta.push_back(estreito(n) + (p ? " (mudou de tamanho)" : ""));
            return -1;
        };
        constexpr size_t PONTEIRO = sizeof(void*), VETOR = 3 * sizeof(double), LISTA = sizeof(Lista16);

        o.util = achar<UObject>(u"/Script/Pal.Default__PalUtility");
        if (!o.util) falta.push_back("PalUtility");
        o.pal = classe(u"/Script/Pal.PalCharacter");
        o.jogador = classe(u"/Script/Pal.PalPlayerCharacter");
        o.gerente = fn(u"/Script/Pal.PalUtility:GetNPCManager");
        o.g_ctx = pos(o.gerente, u"WorldContextObject", PONTEIRO);
        o.g_volta = pos(o.gerente, u"ReturnValue", PONTEIRO);
        o.controle = pos(classe(u"/Script/Pal.PalNPCManager"), u"NPCAIControllerBaseClass", PONTEIRO);
        UStruct* info = estrutura(u"/Script/Pal.PalNPCSpawnInfo");
        o.i_tamanho = info ? info->GetStructureSize() : 0;
        o.i_controle = pos(info, u"ControllerClass", PONTEIRO);
        o.i_especie = pos(info, u"CharacterID", sizeof(FName));
        o.i_nivel = pos(info, u"Level", sizeof(int32_t));
        o.i_lugar = pos(info, u"Location", VETOR);
        o.criar = fn(u"/Script/Pal.PalNPCManager:SpawnNPCForServer");
        o.c_info = pos(o.criar, u"SpawnInfo", static_cast<size_t>(o.i_tamanho));
        o.c_volta = pos(o.criar, u"ReturnValue", PONTEIRO);
        o.ator = fn(u"/Script/Pal.PalIndividualCharacterHandle:TryGetIndividualActor");
        o.a_volta = pos(o.ator, u"ReturnValue", PONTEIRO);
        o.parametro = fn(u"/Script/Pal.PalIndividualCharacterHandle:TryGetIndividualParameter");
        o.p_volta = pos(o.parametro, u"ReturnValue", PONTEIRO);
        UStruct* id = estrutura(u"/Script/Pal.PalInstanceID");
        o.punho_id = pos(classe(u"/Script/Pal.PalIndividualCharacterHandle"), u"ID", id ? static_cast<size_t>(id->GetStructureSize()) : 0) + pos(id, u"InstanceId", sizeof(Guid));
        o.lugar = fn(u"/Script/Engine.Actor:K2_GetActorLocation");
        o.l_volta = pos(o.lugar, u"ReturnValue", VETOR);
        o.destruir = fn(u"/Script/Engine.Actor:K2_DestroyActor");
        o.capturar = fn(u"/Script/Pal.PalUtility:PalCaptureSuccess");
        o.x_jogador = pos(o.capturar, u"AttackerPlayer", PONTEIRO);
        o.x_pal = pos(o.capturar, u"Monster", PONTEIRO);
        o.estatico = pos(o.pal, u"StaticCharacterParameterComponent", PONTEIRO);
        UClass* est = classe(u"/Script/Pal.PalStaticCharacterParameterComponent");
        o.incapturavel = est ? RC::Unreal::CastField<FBoolProperty>(est->GetPropertyByNameInChain(u"IsUncapturable")) : nullptr;
        if (!o.incapturavel) falta.push_back("IsUncapturable");
        o.tipo = fn(u"/Script/Pal.PalStaticCharacterParameterComponent:SetSpawnedCharacterType");
        o.t_tipo = pos(o.tipo, u"SpawnedType", 1);

        UClass* ind = classe(u"/Script/Pal.PalIndividualCharacterParameter");
        o.por_passiva = fn(u"/Script/Pal.PalIndividualCharacterParameter:AddPassiveSkill");
        o.pp_nome = pos(o.por_passiva, u"AddSkill", sizeof(FName));
        o.tirar_passiva = fn(u"/Script/Pal.PalIndividualCharacterParameter:RemovePassiveSkill");
        o.tp_nome = pos(o.tirar_passiva, u"SkillId", sizeof(FName));
        o.por_trabalho = fn(u"/Script/Pal.PalIndividualCharacterParameter:SetWorkSuitabilityAddRank");
        o.pt_qual = pos(o.por_trabalho, u"WorkSuitability", 1);
        o.pt_soma = pos(o.por_trabalho, u"addRank", sizeof(int32_t));
        o.ver_trabalho = fn(u"/Script/Pal.PalIndividualCharacterParameter:GetWorkSuitabilityRankWithCharacterRank");
        o.vt_qual = pos(o.ver_trabalho, u"WorkSuitability", 1);
        o.vt_volta = pos(o.ver_trabalho, u"ReturnValue", sizeof(int32_t));
        o.limpar_golpes = fn(u"/Script/Pal.PalIndividualCharacterParameter:ClearEquipWaza");
        o.por_golpe = fn(u"/Script/Pal.PalIndividualCharacterParameter:AddEquipWaza");
        o.pg_golpe = pos(o.por_golpe, u"WazaID", sizeof(uint16_t));
        o.encher = fn(u"/Script/Pal.PalIndividualCharacterParameter:FullRecoveryHP");
        o.avisar = fn(u"/Script/Pal.PalIndividualCharacterParameter:OnRep_SaveParameter");

        UStruct* s = estrutura(u"/Script/Pal.PalIndividualCharacterSaveParameter");
        const size_t salvo = s ? static_cast<size_t>(s->GetStructureSize()) : 0;
        o.salvo = pos(ind, u"SaveParameter", salvo);
        o.espelho = pos(ind, u"SaveParameterMirror", salvo);
        o.nivel = pos(s, u"Level", 1);
        o.sexo = pos(s, u"Gender", 1);
        o.estrelas = pos(s, u"Rank", 1);
        o.estrelas_exp = pos(s, u"RankUpExp", 2);
        o.a_vida = pos(s, u"Rank_HP", 1);
        o.a_ataque = pos(s, u"Rank_Attack", 1);
        o.a_defesa = pos(s, u"Rank_Defence", 1);
        o.a_trabalho = pos(s, u"Rank_CraftSpeed", 1);
        o.apelido = pos(s, u"NickName", LISTA);
        o.apelido_filtrado = pos(s, u"FilteredNickName", LISTA);
        o.raro = pos(s, u"IsRarePal", 1);
        o.desperto = pos(s, u"bIsAwakening", 1);
        o.t_vida = pos(s, u"Talent_HP", 1);
        o.t_corpo = pos(s, u"Talent_Melee", 1);
        o.t_tiro = pos(s, u"Talent_Shot", 1);
        o.t_defesa = pos(s, u"Talent_Defense", 1);
        o.passivas = pos(s, u"PassiveSkillList", LISTA);
        o.golpes = pos(s, u"EquipWaza", LISTA);
        o.aprendidos = pos(s, u"MasteredWaza", LISTA);
        o.dono = pos(s, u"OwnerPlayerUId", sizeof(Guid));
        UStruct* v = estrutura(u"/Script/Pal.PalCharacterSlotId");
        o.vaga = pos(s, u"SlotId", v ? static_cast<size_t>(v->GetStructureSize()) : 0) + pos(v, u"SlotIndex", sizeof(int32_t));

        o.golpe_enum = achar<RC::Unreal::UEnum>(u"/Script/Pal.EPalWazaID");
        for (int64_t i = 1; o.golpe_enum && i < 2048; ++i)
        {
            const std::string n = estreito(std::u16string(o.golpe_enum->GetNameByValue(i).ToString()));
            if (const size_t dois = n.rfind(':'); dois != std::string::npos) g_golpes[n.substr(dois + 1)] = static_cast<uint16_t>(i);
        }
        if (g_golpes.empty()) falta.push_back("EPalWazaID");
        g_pronto = falta.empty();
        return falta;
    }

    bool pronto() { return g_pronto; }

    bool lugar_de(void* corpo, Lugar& l)
    {
        auto* c = static_cast<UObject*>(corpo);
        if (!g_pronto || !vivo(c) || !c->IsA(o.jogador)) return false; // montado, o corpo é o do Pal
        Chamar f(o.lugar);
        if (!f.em(c)) return false;
        l = f.volta<Lugar>(o.l_volta);
        return std::isfinite(l.x) && std::isfinite(l.y) && std::isfinite(l.z);
    }

    Punho criar(const Pal& p, const Lugar& onde, std::string& motivo)
    {
        const auto nao = [&](const char* m) { motivo = m; return Punho{}; };
        if (!g_pronto) return nao("esta versão do jogo mudou; veja o log da partida");
        UObject* m = mundo();
        Chamar g(o.gerente);
        UObject* gerente = m && g.por(o.g_ctx, m).em(o.util) ? g.volta<UObject*>(o.g_volta) : nullptr;
        UObject* controle = vivo(gerente) ? objeto_em(gerente, o.controle) : nullptr;
        if (!controle) return nao("o mundo ainda não carregou");
        const Lugar l{onde.x + 300, onde.y, onde.z + 100}; // 3 m ao lado e 1 m acima, para não nascer dentro do jogador nem do chão
        Chamar c(o.criar);
        c.por(o.c_info + o.i_controle, controle).por(o.c_info + o.i_especie, nome(p.id_no_jogo())).por(o.c_info + o.i_nivel, static_cast<int32_t>(p.nivel)).por(o.c_info + o.i_lugar, l);
        UObject* h = c.em(gerente) ? c.volta<UObject*>(o.c_volta) : nullptr;
        if (!vivo(h)) return nao("o jogo não criou esse Pal");
        Punho r{h, {}};
        punho(r);
        return r;
    }

    bool apareceu(Punho& p) { return ator(p) && parametro(p); }

    void aplicar(Punho& p, const Pal& pal, bool golpes)
    {
        UObject* param = parametro(p);
        if (!g_pronto || !param) return;
        uint8_t* s = campo<uint8_t>(param, o.salvo);
        for (const int32_t copia : {o.salvo, o.espelho}) escrever_campos(campo<uint8_t>(param, copia), pal);
        if (pal.tem_passivas) aplicar_passivas(param, s, pal);
        aplicar_trabalhos(param, pal); // depois das estrelas, que já somam no trabalho
        if (golpes) aplicar_golpes(param, s, pal);
        Chamar(o.encher).em(param); // a vida máxima mudou com os valores
        Chamar(o.avisar).em(param);
        if (UObject* a = ator(p))
            if (UObject* e = objeto_em(a, o.estatico))
            {
                o.incapturavel->SetPropertyValueInContainer(e, false);
                Chamar(o.tipo).por(o.t_tipo, static_cast<uint8_t>(pal.desperto ? 2 : pal.raro ? 1 : 0)).em(e); // o brilho
            }
    }

    std::vector<Falha> conferir(Punho& p, const Pal& pal)
    {
        UObject* param = parametro(p);
        if (!g_pronto || !param) return {{"tudo", ""}};
        std::vector<Falha> f;
        uint8_t* s = campo<uint8_t>(param, o.salvo);
        const auto b = [&](const char* campo_, int32_t pos, int quer) { if (quer >= 0 && *campo<uint8_t>(s, pos) != quer) f.push_back({campo_, ""}); };
        b("nivel", o.nivel, pal.nivel);
        b("estrelas", o.estrelas, pal.estrelas + 1);
        b("sexo", o.sexo, pal.sexo ? pal.sexo : -1);
        b("raro", o.raro, pal.raro ? 1 : -1);
        b("desperto", o.desperto, pal.desperto ? 1 : -1);
        for (const auto& [pos, quer] : {std::pair{o.a_vida, pal.a_vida}, {o.a_ataque, pal.a_ataque}, {o.a_defesa, pal.a_defesa}, {o.a_trabalho, pal.a_trabalho}}) b("almas", pos, quer);
        for (const auto& [pos, quer] : {std::pair{o.t_vida, pal.t_vida}, {o.t_tiro, pal.t_ataque}, {o.t_defesa, pal.t_defesa}}) b("talentos", pos, quer);
        if (!pal.apelido.empty())
        {
            const auto t = ler_lista<char16_t>(s, o.apelido);
            if (t.empty() || std::u16string(t.begin(), t.end() - 1) != utf16(pal.apelido)) f.push_back({"apelido", ""});
        }
        const auto passivas = ler_lista<FName>(s, o.passivas);
        for (const auto& id : pal.passivas)
            if (!tem(passivas, nome(id))) f.push_back({"passivas", id});
        const auto golpes = ler_lista<uint16_t>(s, o.golpes);
        for (const auto& id : pal.golpes)
            if (const auto g = g_golpes.find(id); g == g_golpes.end() || !tem(golpes, g->second)) f.push_back({"golpes", id});
        for (const auto& [qual, alvo] : trabalhos(param, pal))
            if (ver_trabalho(param, qual) < alvo) f.push_back({"trabalho", std::to_string(qual)});
        return f;
    }

    bool capturar(void* corpo, Punho& p)
    {
        auto* c = static_cast<UObject*>(corpo);
        UObject* a = ator(p);
        return g_pronto && a && vivo(c) && c->IsA(o.jogador) && Chamar(o.capturar).por(o.x_jogador, c).por(o.x_pal, a).em(o.util);
    }

    bool existe(Punho& p) { return parametro(p) != nullptr; }

    std::string dono(Punho& p)
    {
        UObject* x = parametro(p);
        return x ? texto(campo<Guid>(x, o.salvo + o.dono)) : std::string();
    }

    int vaga(Punho& p)
    {
        UObject* x = parametro(p);
        return x ? *campo<int32_t>(x, o.salvo + o.vaga) : -1;
    }

    bool remover(Punho& p)
    {
        UObject* a = ator(p);
        return a && parametro(p) && dono(p).empty() && Chamar(o.destruir).em(a);
    }
}
