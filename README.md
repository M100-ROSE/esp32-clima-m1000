# 🌦 ESP32 Clima M-1000 — C++ portátil + firmware

Estação climática caseira: um **núcleo C++ portátil** (`src/clima.hpp`, sem dependências de Arduino) que filtra leituras de sensor, calcula sensação térmica, ponto de orvalho e conforto, e classifica alertas; mais um **firmware para ESP32** que usa esse mesmo núcleo.

## O que o núcleo faz

- **Filtro de média móvel** — suaviza o ruído do sensor e rejeita leituras `NaN`/falhas.
- **Sensação térmica** (índice de calor de Steadman) e **ponto de orvalho** (Magnus).
- **Classificação de conforto**: abafado, quente, confortável, ameno, frio.
- **Alertas com limiares** (`NORMAL`, `ATENCAO`, `CRITICO`): calor extremo, umidade altíssima/secta, frio extremo ou sensor falho viram atenção/crítico.

## Testes de host (sem hardware)

```bash
make test
# ou diretamente:
g++ -std=c++17 -O2 -Wall -o clima_test tests/test_clima.cpp && ./clima_test
```

No Windows com MinGW: `g++ -std=c++17 -O2 -Wall -o clima_test.exe tests/test_clima.cpp` e rode o `.exe`.

Saída real dos testes no host (Windows/MinGW):

```
ok: sensacao abaixo de 26C = T
ok: sensacao em dia abafado > 35C
ok: orvalho 25C/60% ~ 16.7C
ok: orvalho sobe com umidade
ok: conforto ameno
ok: conforto abafado
ok: conforto frio
ok: alerta normal em dia ameno
ok: alerta critico no calor extremo
ok: alerta atencao em ar seco
ok: sensor falho = critico
ok: media movel simples
ok: media movel desliza janela
ok: media movel respeita janela
ok: filtro aceita leitura valida
ok: filtro rejeita NaN
ok: filtro trava umidade em 100%
ok: resumo contem o nivel de alerta
ok: nome do nivel ATENCAO

19/19 testes passaram.
```

## Firmware ESP32

1. Copie `src/clima.hpp` para a pasta de `firmware/esp32_clima.ino` (mesma pasta do sketch).
2. Na Arduino IDE, instale a biblioteca **DHT sensor library (Adafruit)**.
3. Ligue o DHT22: VCC→3.3V, DATA→GPIO15, NC→GND. LED no GPIO2 (ou o LED embutido), buzzer opcional no GPIO5.
4. Descomente o bloco do DHT em `lerSensor()` (está comentado e usa valores de demonstração) e grave no ESP32.
5. Abra o Monitor Serial a 115200 baud: a cada 5 s sai um resumo como
   `24.300000C sensacao ... umidade ...% orvalho ...C conforto confortavel alerta NORMAL`.
   O LED acende em atenção, pisca (e o buzzer apita) em crítico.

## Estrutura

- `src/clima.hpp` — núcleo C++17 header-only, portátil (host + ESP32)
- `tests/test_clima.cpp` — testes do núcleo compilados com g++
- `firmware/esp32_clima.ino` — sketch ESP32/DHT22 com LED e buzzer de alerta
- `Makefile` — build/test de host
