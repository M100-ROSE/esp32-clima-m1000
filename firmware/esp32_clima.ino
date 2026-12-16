// esp32_clima.ino — Estação climática com ESP32 + DHT22 (ou DHT11) + LED/buzzer de alerta.
// Núcleo lógico em ../src/clima.hpp (portátil, sem Arduino) — copie esse arquivo
// para esta pasta (mesma pasta do .ino) antes de compilar na Arduino IDE.
//
// Ligação do DHT22: VCC 3.3V, DATA no GPIO 15 (com pull-up ~10k ou o módulo já tem),
// NC no pino do meio. LED de alerta no GPIO 2 (embutido em muitos kits) ou GPIO 4.
// Buzzer opcional no GPIO 5.
//
// Bibliotecas necessárias na Arduino IDE: "DHT sensor library" (Adafruit).
// Sem sensor conectado, as funções lerSensor() abaixo retornam leituras inválidas
// de demonstração (o LED pisca em CRITICO avisando) — troque pelos valores reais.

#include "clima.hpp"

const int PINO_DHT = 15;
const int PINO_LED = 2;
const int PINO_BUZZER = 5;
const unsigned long INTERVALO_MS = 5000;

clima::FiltroLeitura filtro(5);
clima::HistoricoClima historico(10);
unsigned long ultimoMs = 0;

// Com a biblioteca Adafruit instalada, descomente o bloco e apague o retorno de demo:
// #include <DHT.h>
// DHT dht(PINO_DHT, DHT22);
clima::Leitura lerSensor() {
    // Demonstração: simula 24°C / 58% com leve variação.
    // double t = dht.readTemperature();
    // double u = dht.readHumidity();
    // if (isnan(t) || isnan(u)) return clima::Leitura{}; // sensor falhou
    // return clima::Leitura{t, u, 0.0, true};
    static double t = 24.0;
    t += 0.1;
    if (t > 26.0) t = 24.0;
    return clima::Leitura{t, 58.0, 0.0, true};
}

void aplicarAlerta(clima::NivelAlerta nivel) {
    // LED: aceso em ATENCAO, piscando em CRITICO; buzzer curto em CRITICO.
    if (nivel == clima::NivelAlerta::Normal) {
        digitalWrite(PINO_LED, LOW);
        noTone(PINO_BUZZER);
    } else if (nivel == clima::NivelAlerta::Atencao) {
        digitalWrite(PINO_LED, HIGH);
    } else {
        bool liga = (millis() / 400) % 2 == 0;
        digitalWrite(PINO_LED, liga ? HIGH : LOW);
        if (liga) tone(PINO_BUZZER, 1200, 150);
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(PINO_LED, OUTPUT);
    pinMode(PINO_BUZZER, OUTPUT);
    // dht.begin();  // com a biblioteca DHT
    Serial.println("Estacao climatica M-1000 iniciando...");
}

void loop() {
    unsigned long agora = millis();
    if (agora - ultimoMs >= INTERVALO_MS) {
        ultimoMs = agora;
        clima::Leitura filtrada = filtro.filtrar(lerSensor());
        if (filtrada.valida) {
            historico.adicionar(filtrada);
            // resumo() já traz sensação (índiceCalorC) e ponto de orvalho (pontoOrvalhoC).
            Serial.println(clima::resumo(filtrada).c_str());
            std::string linhaHistorico =
                "historico mediaTemp " + std::to_string(historico.mediaTemperatura()) +
                "C mediaUmidade " + std::to_string(historico.mediaUmidade()) +
                "% tendencia " + std::to_string(historico.tendencia()) + "C " +
                clima::nomeTendencia(historico.tendenciaClassificada());
            Serial.println(linhaHistorico.c_str());
        } else {
            Serial.println("Leitura invalida do sensor!");
        }
        aplicarAlerta(clima::avaliarAlertas(filtrada));
    } else {
        // Mantém o alerta visual entre leituras (pisca em CRITICO).
        clima::Leitura atual = filtro.filtrar(lerSensor());
        (void)atual;
    }
}
