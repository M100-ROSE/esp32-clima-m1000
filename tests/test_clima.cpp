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

    std::cout << "\n" << (total - falhas) << "/" << total << " testes passaram.\n";
    return falhas == 0 ? 0 : 1;
}
