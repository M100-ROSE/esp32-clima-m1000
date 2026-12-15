// clima.hpp — núcleo portátil de lógica climática (sem dependências de Arduino).
// Usado tanto no firmware do ESP32 quanto nos testes de host (g++).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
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

// Sensação térmica (índice de calor simplificado, fórmula de Steadman):
// ST = T + umidade% * 0.05 * (T - ...) — usamos aproximação linear clássica:
inline double sensacaoTermica(double temperaturaC, double umidadePct) {
    const double t = temperaturaC;
    const double u = umidadePct;
    // Aproximação do índice de calor (válida ~26–42 °C), senão devolve T.
    if (t < 26.0) return t;
    double hi = -8.78469475556 + 1.61139411 * t + 2.33854883882 * u -
                0.14611605 * t * u - 0.012308094 * t * t - 0.0164248274 * u * u +
                0.002211732 * t * t * u + 0.00072546 * t * u * u -
                0.000003582 * t * t * u * u;
    return hi;
}

// Ponto de orvalho pela fórmula de Magnus (a=17.27, b=237.7 °C).
inline double pontoOrvalho(double temperaturaC, double umidadePct) {
    if (umidadePct <= 0.0) return temperaturaC;
    const double a = 17.27, b = 237.7;
    double alpha = std::log(umidadePct / 100.0) + (a * temperaturaC) / (b + temperaturaC);
    return (b * alpha) / (a - alpha);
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
           std::to_string(sensacaoTermica(leitura.temperaturaC, leitura.umidadePct)) +
           "C umidade " + std::to_string(leitura.umidadePct) + "% orvalho " +
           std::to_string(pontoOrvalho(leitura.temperaturaC, leitura.umidadePct)) +
           "C conforto " + conforto(leitura.temperaturaC, leitura.umidadePct) +
           " alerta " + nomeNivel(avaliarAlertas(leitura));
}

}  // namespace clima
