// Testes de host do núcleo climático — compilar com g++ (ver Makefile/README).
#include "../src/clima.hpp"

#include <cmath>
#include <iostream>

static int falhas = 0;
static int total = 0;

#define CHECK(cond, nome)                                     \
    do {                                                      \
        ++total;                                              \
        if (!(cond)) {                                        \
            std::cout << "FALHOU: " << nome << "\n";          \
            ++falhas;                                         \
        } else {                                              \
            std::cout << "ok: " << nome << "\n";              \
        }                                                     \
    } while (0)

static bool perto(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

int main() {
    using namespace clima;

    // Sensação térmica: abaixo de 26°C devolve a própria temperatura.
    CHECK(perto(sensacaoTermica(20.0, 50.0), 20.0, 0.001), "sensacao abaixo de 26C = T");
    // Dia quente e úmido deve parecer mais quente que a temperatura real.
    CHECK(sensacaoTermica(32.0, 75.0) > 35.0, "sensacao em dia abafado > 35C");

    // Ponto de orvalho (Magnus): 25°C a 60% ≈ 16,7°C.
    CHECK(perto(pontoOrvalho(25.0, 60.0), 16.7, 0.3), "orvalho 25C/60% ~ 16.7C");
    // Umidade maior => orvalho mais próximo da temperatura.
    CHECK(pontoOrvalho(25.0, 90.0) > pontoOrvalho(25.0, 40.0), "orvalho sobe com umidade");

    CHECK(conforto(23.0, 50.0) == "confortavel", "conforto ameno");
    CHECK(conforto(30.0, 80.0) == "abafado", "conforto abafado");
    CHECK(conforto(10.0, 50.0) == "frio", "conforto frio");

    Leitura ok{23.0, 55.0, 1013.0, true};
    CHECK(avaliarAlertas(ok) == NivelAlerta::Normal, "alerta normal em dia ameno");

    Leitura quente{33.0, 70.0, 1013.0, true};
    CHECK(avaliarAlertas(quente) == NivelAlerta::Critico, "alerta critico no calor extremo");

    Leitura seco{24.0, 20.0, 1013.0, true};
    CHECK(avaliarAlertas(seco) == NivelAlerta::Atencao, "alerta atencao em ar seco");

    Leitura invalida{0.0, 0.0, 0.0, false};
    CHECK(avaliarAlertas(invalida) == NivelAlerta::Critico, "sensor falho = critico");

    MediaMovel media(3);
    media.adicionar(20.0);
    media.adicionar(22.0);
    media.adicionar(24.0);
    CHECK(perto(media.media(), 22.0, 0.001), "media movel simples");
    media.adicionar(26.0);  // janela desliza: sai o 20
    CHECK(perto(media.media(), 24.0, 0.001), "media movel desliza janela");
    CHECK(media.tamanho() == 3, "media movel respeita janela");

    FiltroLeitura filtro(3);
    Leitura f1 = filtro.filtrar(Leitura{20.0, 50.0, 0.0, true});
    CHECK(f1.valida && perto(f1.temperaturaC, 20.0, 0.001), "filtro aceita leitura valida");
    Leitura f2 = filtro.filtrar(Leitura{NAN, 50.0, 0.0, true});
    CHECK(!f2.valida, "filtro rejeita NaN");
    Leitura f3 = filtro.filtrar(Leitura{26.0, 110.0, 0.0, true});  // umidade > 100% é travada
    CHECK(f3.valida && f3.umidadePct <= 100.0, "filtro trava umidade em 100%");

    std::string r = resumo(ok);
    CHECK(r.find("NORMAL") != std::string::npos, "resumo contem o nivel de alerta");
    CHECK(nomeNivel(NivelAlerta::Atencao) == "ATENCAO", "nome do nivel ATENCAO");

    // --- Novidades: indice de calor (Rothfusz), orvalho (NaN se invalido) e HistoricoClima ---
    // Rothfusz: 32C/70% = 40,4C pela regressao; tabelas de referencia arredondam ~40,9C.
    CHECK(perto(indiceCalorC(32.0, 70.0), 40.9, 1.0), "indice calor 32C/70% ~ 40.9C (tabela)");
    CHECK(perto(indiceCalorC(32.0, 70.0), 40.4, 0.3), "indice calor 32C/70% = 40.4C (Rothfusz)");
    CHECK(perto(indiceCalorC(32.0, 30.0), 32.0, 0.001), "indice calor umidade <40% = T");
    CHECK(perto(indiceCalorC(25.0, 80.0), 25.0, 0.001), "indice calor temp baixa = T");
    CHECK(perto(sensacaoTermica(32.0, 70.0), indiceCalorC(32.0, 70.0), 0.001),
          "sensacaoTermica = indiceCalorC (compat)");
    CHECK(indiceCalorC(32.0, 70.0) > indiceCalorC(32.0, 40.0), "indice calor sobe com umidade");
    CHECK(std::isnan(indiceCalorC(NAN, 70.0)), "indice calor NaN = NaN");

    CHECK(perto(pontoOrvalhoC(25.0, 50.0), 13.9, 0.3), "orvalhoC 25C/50% ~ 13.9C");
    CHECK(perto(pontoOrvalhoC(25.0, 100.0), 25.0, 0.001), "orvalhoC saturado = T");
    CHECK(std::isnan(pontoOrvalhoC(25.0, 0.0)), "orvalho umidade 0 = NaN");
    CHECK(std::isnan(pontoOrvalhoC(25.0, 110.0)), "orvalho umidade >100 = NaN");
    CHECK(perto(pontoOrvalho(25.0, 60.0), pontoOrvalhoC(25.0, 60.0), 0.001),
          "pontoOrvalho = pontoOrvalhoC (compat)");

    HistoricoClima subindo(4);
    subindo.adicionar(Leitura{20.0, 50.0, 0.0, true});
    subindo.adicionar(21.0, 52.0);  // overload temperatura/umidade
    subindo.adicionar(Leitura{22.0, 54.0, 0.0, true});
    subindo.adicionar(23.0, 56.0);
    CHECK(perto(subindo.mediaTemperatura(), 21.5, 0.001), "historico media temperatura");
    CHECK(perto(subindo.mediaUmidade(), 53.0, 0.001), "historico media umidade");
    CHECK(perto(subindo.tendencia(), 2.0, 0.001), "historico tendencia serie crescente");
    CHECK(subindo.tendenciaClassificada() == Tendencia::Aquecendo && subindo.aquecendo(),
          "historico aquecendo");
    CHECK(nomeTendencia(Tendencia::Aquecendo) == "AQUECENDO", "nome tendencia AQUECENDO");

    HistoricoClima caindo(4);
    caindo.adicionar(26.0, 60.0);
    caindo.adicionar(24.0, 60.0);
    caindo.adicionar(22.0, 60.0);
    caindo.adicionar(20.0, 60.0);
    CHECK(perto(caindo.tendencia(), -4.0, 0.001), "historico tendencia serie decrescente");
    CHECK(caindo.tendenciaClassificada() == Tendencia::Esfriando && caindo.esfriando(),
          "historico esfriando");

    HistoricoClima estavel(4);
    for (int i = 0; i < 4; ++i) estavel.adicionar(22.0, 50.0);
    CHECK(perto(estavel.tendencia(), 0.0, 0.001) &&
              estavel.tendenciaClassificada() == Tendencia::Estavel && !estavel.aquecendo() &&
              !estavel.esfriando(),
          "historico estavel");

    HistoricoClima janelaHist(3);
    janelaHist.adicionar(20.0, 50.0);
    janelaHist.adicionar(21.0, 50.0);
    janelaHist.adicionar(22.0, 50.0);
    janelaHist.adicionar(23.0, 50.0);  // janela desliza: sai o 20
    CHECK(janelaHist.tamanho() == 3 && perto(janelaHist.mediaTemperatura(), 22.0, 0.001),
          "historico janela deslizante");

    HistoricoClima vazio(5);
    CHECK(vazio.tamanho() == 0 && perto(vazio.mediaTemperatura(), 0.0, 0.001) &&
              perto(vazio.tendencia(), 0.0, 0.001) &&
              vazio.tendenciaClassificada() == Tendencia::Estavel && !vazio.aquecendo(),
          "historico vazio = 0/estavel");

    subindo.adicionar(Leitura{NAN, 50.0, 0.0, true});
    subindo.adicionar(Leitura{99.0, 50.0, 0.0, false});
    CHECK(subindo.tamanho() == 4 && perto(subindo.mediaTemperatura(), 21.5, 0.001),
          "historico ignora leitura invalida");

    std::cout << "\n" << (total - falhas) << "/" << total << " testes passaram.\n";
    return falhas == 0 ? 0 : 1;
}
