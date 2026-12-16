// clima.hpp — núcleo portátil de lógica climática (sem dependências de Arduino).
// Usado tanto no firmware do ESP32 quanto nos testes de host (g++).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace clima {

struct Leitura {
    double temperaturaC = 0.0;   // °C
    double umidadePct = 0.0;     // % (0–100)
    double pressaoHpa = 0.0;     // hPa (0 = sem sensor de pressão)
    bool valida = false;         // false quando o sensor falhou (NaN etc.)
};

enum class NivelAlerta { Normal, Atencao, Critico };

inline std::string nomeNivel(NivelAlerta nivel) {
    switch (nivel) {
        case NivelAlerta::Critico: return "CRITICO";
        case NivelAlerta::Atencao: return "ATENCAO";
        default: return "NORMAL";
    }
}

// Sensação térmica — índice de calor de Rothfusz (regressão NOAA/NWS), já
// convertida para °C (equivalente a aplicar Rothfusz com T em °F e voltar p/ °C;
// ex.: 32 °C/70% ≈ 40,4 °C — tabelas arredondam ~40,9 °C).
// Critério de domínio (documentado): a regressão só vale para T >= 26,0 °C e
// umidade >= 40%. Abaixo de qualquer um dos limites devolve a própria tempC
// (fora do domínio a fórmula pode até dar valor < T em ar seco). Entrada NaN
// devolve NaN; umidade > 100% é limitada a 100% (saturação física).
inline double indiceCalorC(double tempC, double umidadePct) {
    if (std::isnan(tempC) || std::isnan(umidadePct)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (tempC < 26.0 || umidadePct < 40.0) return tempC;
    const double t = tempC;
    const double u = umidadePct > 100.0 ? 100.0 : umidadePct;
    return -8.78469475556 + 1.61139411 * t + 2.33854883882 * u -
           0.14611605 * t * u - 0.012308094 * t * t - 0.0164248274 * u * u +
           0.002211732 * t * t * u + 0.00072546 * t * u * u -
           0.000003582 * t * t * u * u;
}

// Nome antigo mantido por compatibilidade — é o índice de calor acima.
inline double sensacaoTermica(double temperaturaC, double umidadePct) {
    return indiceCalorC(temperaturaC, umidadePct);
}

// Ponto de orvalho pela fórmula de Magnus (a=17.27, b=237.7 °C):
//   alpha = ln(RH/100) + (a*T)/(b+T);  Td = b*alpha/(a-alpha)
// Ex.: 25 °C/50% ≈ 13,9 °C; com RH=100%, Td == T.
// Comportamento p/ entrada inválida (documentado): umidade <= 0%, > 100% ou
// NaN (ou T == -b, singularidade) devolve quiet_NaN — testar com std::isnan().
// Não devolve T disfarçando dado ausente (a versão antiga devolvia T p/ RH<=0).
inline double pontoOrvalhoC(double tempC, double umidadePct) {
    const double a = 17.27, b = 237.7;
    if (std::isnan(tempC) || std::isnan(umidadePct) || umidadePct <= 0.0 ||
        umidadePct > 100.0 || tempC == -b) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    double alpha = std::log(umidadePct / 100.0) + (a * tempC) / (b + tempC);
    if (a - alpha == 0.0) return std::numeric_limits<double>::quiet_NaN();
    return (b * alpha) / (a - alpha);
}

// Nome antigo mantido por compatibilidade — é o ponto de orvalho acima.
inline double pontoOrvalho(double temperaturaC, double umidadePct) {
    return pontoOrvalhoC(temperaturaC, umidadePct);
}

inline std::string conforto(double temperaturaC, double umidadePct) {
    if (temperaturaC >= 28.0 && umidadePct >= 70.0) return "abafado";
    if (temperaturaC >= 26.0) return "quente";
    if (temperaturaC >= 20.0 && temperaturaC <= 25.0) return "confortavel";
    if (temperaturaC <= 14.0) return "frio";
    return "ameno";
}

// Avaliação de alertas com limiares pensados para um quarto/estação caseira.
inline NivelAlerta avaliarAlertas(const Leitura& leitura) {
    if (!leitura.valida) return NivelAlerta::Critico;
    double sensacao = sensacaoTermica(leitura.temperaturaC, leitura.umidadePct);
    if (sensacao >= 36.0 || leitura.temperaturaC >= 35.0 || leitura.umidadePct >= 90.0 ||
        leitura.temperaturaC <= 2.0) {
        return NivelAlerta::Critico;
    }
    if (sensacao >= 32.0 || leitura.temperaturaC >= 30.0 || leitura.umidadePct >= 80.0 ||
        leitura.umidadePct <= 25.0 || leitura.temperaturaC <= 8.0) {
        return NivelAlerta::Atencao;
    }
    return NivelAlerta::Normal;
}

// Média móvel simples para suavizar ruído do sensor (janela deslizante).
class MediaMovel {
  public:
    explicit MediaMovel(std::size_t janela = 5) : janela_(janela ? janela : 1) {}

    void adicionar(double valor) {
        valores_.push_back(valor);
        while (valores_.size() > janela_) valores_.erase(valores_.begin());
    }

    double media() const {
        if (valores_.empty()) return 0.0;
        double soma = 0.0;
        for (double v : valores_) soma += v;
        return soma / static_cast<double>(valores_.size());
    }

    std::size_t tamanho() const { return valores_.size(); }

  private:
    std::size_t janela_;
    std::vector<double> valores_;
};

enum class Tendencia { Aquecendo, Estavel, Esfriando };

inline std::string nomeTendencia(Tendencia tendencia) {
    switch (tendencia) {
        case Tendencia::Aquecendo: return "AQUECENDO";
        case Tendencia::Esfriando: return "ESFRIANDO";
        default: return "ESTAVEL";
    }
}

// Histórico das últimas N leituras válidas (janela fixa deslizante) com média
// móvel e tendência térmica. Leituras inválidas/NaN são ignoradas (não entram).
// tendencia() = média da 2ª metade − média da 1ª metade da janela, em °C;
// com N ímpar o elemento central é ignorado (metades simétricas de tamanho n/2).
// Classificação (limiar documentado de ±0,5 °C): acima disso Aquecendo,
// abaixo de −0,5 °C Esfriando, senão Estavel. Vazio: médias 0,0 (mesma
// convenção de MediaMovel) e tendência 0,0/Estavel.
class HistoricoClima {
  public:
    explicit HistoricoClima(std::size_t janela = 10) : janela_(janela ? janela : 1) {}

    void adicionar(const Leitura& leitura) {
        if (!leitura.valida || std::isnan(leitura.temperaturaC) ||
            std::isnan(leitura.umidadePct)) {
            return;
        }
        leituras_.push_back(leitura);
        while (leituras_.size() > janela_) leituras_.erase(leituras_.begin());
    }

    void adicionar(double temperaturaC, double umidadePct) {
        adicionar(Leitura{temperaturaC, umidadePct, 0.0, true});
    }

    double mediaTemperatura() const {
        if (leituras_.empty()) return 0.0;
        double soma = 0.0;
        for (const Leitura& l : leituras_) soma += l.temperaturaC;
        return soma / static_cast<double>(leituras_.size());
    }

    double mediaUmidade() const {
        if (leituras_.empty()) return 0.0;
        double soma = 0.0;
        for (const Leitura& l : leituras_) soma += l.umidadePct;
        return soma / static_cast<double>(leituras_.size());
    }

    double tendencia() const {
        const std::size_t metade = leituras_.size() / 2;
        if (metade == 0) return 0.0;
        double soma1 = 0.0, soma2 = 0.0;
        for (std::size_t i = 0; i < metade; ++i) soma1 += leituras_[i].temperaturaC;
        for (std::size_t i = leituras_.size() - metade; i < leituras_.size(); ++i) {
            soma2 += leituras_[i].temperaturaC;
        }
        return soma2 / static_cast<double>(metade) - soma1 / static_cast<double>(metade);
    }

    Tendencia tendenciaClassificada() const {
        double t = tendencia();
        if (t > 0.5) return Tendencia::Aquecendo;
        if (t < -0.5) return Tendencia::Esfriando;
        return Tendencia::Estavel;
    }

    bool aquecendo() const { return tendenciaClassificada() == Tendencia::Aquecendo; }
    bool esfriando() const { return tendenciaClassificada() == Tendencia::Esfriando; }
    std::size_t tamanho() const { return leituras_.size(); }

  private:
    std::size_t janela_;
    std::vector<Leitura> leituras_;
};

// Filtra uma leitura bruta: descarta NaN/vazio e aplica médias móveis separadas.
class FiltroLeitura {
  public:
    explicit FiltroLeitura(std::size_t janela = 5) : temp_(janela), umidade_(janela) {}

    Leitura filtrar(const Leitura& bruta) {
        if (!bruta.valida || std::isnan(bruta.temperaturaC) || std::isnan(bruta.umidadePct)) {
            return Leitura{};  // inválida
        }
        temp_.adicionar(bruta.temperaturaC);
        umidade_.adicionar(bruta.umidadePct);
        Leitura filtrada = bruta;
        filtrada.temperaturaC = temp_.media();
        double u = umidade_.media();
        filtrada.umidadePct = u < 0.0 ? 0.0 : (u > 100.0 ? 100.0 : u);
        filtrada.valida = true;
        return filtrada;
    }

  private:
    MediaMovel temp_;
    MediaMovel umidade_;
};

// Resumo textual pronto para serial/display: "23.4°C .. 61% .. NORMAL"
inline std::string resumo(const Leitura& leitura) {
    return std::to_string(leitura.temperaturaC) + "C sensacao " +
           std::to_string(indiceCalorC(leitura.temperaturaC, leitura.umidadePct)) +
           "C umidade " + std::to_string(leitura.umidadePct) + "% orvalho " +
           std::to_string(pontoOrvalhoC(leitura.temperaturaC, leitura.umidadePct)) +
           "C conforto " + conforto(leitura.temperaturaC, leitura.umidadePct) +
           " alerta " + nomeNivel(avaliarAlertas(leitura));
}

}  // namespace clima
