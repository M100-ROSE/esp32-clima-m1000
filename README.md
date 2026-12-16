# 🌦 ESP32 Clima M-1000 — C++ portátil + firmware

Estação climática caseira: um **núcleo C++ portátil** (`src/clima.hpp`, sem dependências de Arduino) que filtra leituras de sensor, calcula sensação térmica, ponto de orvalho e conforto, e classifica alertas; mais um **firmware para ESP32** que usa esse mesmo núcleo.

## O que o núcleo faz

- **Filtro de média móvel** — suaviza o ruído do sensor e rejeita leituras `NaN`/falhas.
- **Sensação térmica** (índice de calor de Rothfusz, `indiceCalorC`), **ponto de orvalho** (Magnus, `pontoOrvalhoC`) e **histórico com tendência** (`HistoricoClima`) — ver "Novidades".
- **Classificação de conforto**: abafado, quente, confortável, ameno, frio.
- **Alertas com limiares** (`NORMAL`, `ATENCAO`, `CRITICO`): calor extremo, umidade altíssima/secta, frio extremo ou sensor falho viram atenção/crítico.

## Novidades

### Sensação térmica — `indiceCalorC(tempC, umidadePct)`

Índice de calor de **Rothfusz** (NOAA/NWS). Como a regressão é definida em °F (`T` em °F, `R` = umidade em %), o código usa o polinômio equivalente já convertido para °C:

```text
HI_F = -42.379 + 2.04901523·T + 10.14333127·R − 0.22475541·T·R − 6.83783e-3·T²
       − 5.481717e-2·R² + 1.22874e-3·T²·R + 8.5282e-4·T·R² − 1.99e-6·T²·R²
HI_C = (HI_F − 32) · 5/9
```

Critério de domínio (documentado no header): abaixo de **26,0 °C** ou com umidade **< 40%** a regressão não se aplica (em ar seco ela até devolveria valor < T), então a função devolve a própria `tempC`. Entrada `NaN` devolve `NaN`; umidade > 100% é limitada a 100%.

Exemplos: `indiceCalorC(32, 70) ≈ 40,4 °C` (a regressão dá isso; tabelas de referência arredondam ~40,9 °C — o teste aceita 40,9 ± 1,0 e também trava 40,4 ± 0,3), `indiceCalorC(32, 30) = 32`, `indiceCalorC(20, 80) = 20`.

### Ponto de orvalho — `pontoOrvalhoC(tempC, umidadePct)`

Fórmula de **Magnus** com `a = 17,27` e `b = 237,7 °C`:

```text
alpha = ln(RH/100) + (a·T)/(b+T)
Td = b·alpha/(a−alpha)
```

Exemplos: `pontoOrvalhoC(25, 50) ≈ 13,9 °C`; com RH = 100%, `Td = T`.

Entrada inválida devolve `quiet_NaN` (testar com `std::isnan(...)`): umidade ≤ 0%, > 100% ou `NaN`, ou `T = −b`. **Mudança de comportamento:** a versão antiga de `pontoOrvalho` devolvia `T` para umidade ≤ 0%; agora ela é só um wrapper de `pontoOrvalhoC` e propaga o `NaN` (quem chama, como `resumo()`, deve estar ciente — o `FiltroLeitura` do firmware trava a faixa em 0–100%, mas 0% ainda vira `nan` no texto).

### Tendência e média móvel — `HistoricoClima`

Guarda as últimas N leituras **válidas** (janela fixa deslizante; inválidas/`NaN` são ignoradas) e calcula médias e tendência:

```cpp
clima::HistoricoClima historico(10);            // últimas 10 leituras
historico.adicionar(clima::Leitura{23.0, 55.0, 1013.0, true});
// ou, direto: historico.adicionar(23.0, 55.0);

double mt = historico.mediaTemperatura();       // °C
double mu = historico.mediaUmidade();           // %
double tend = historico.tendencia();            // °C: média da 2ª metade − média da 1ª metade
clima::Tendencia t = historico.tendenciaClassificada();  // Aquecendo | Estavel | Esfriando
bool aq = historico.aquecendo();                // atalhos bool; nomeTendencia(t) -> texto p/ Serial
```

Com N ímpar, o elemento central é ignorado (metades simétricas de tamanho `n/2`). Classificação com limiar de **±0,5 °C**: acima, `Aquecendo`; abaixo de −0,5 °C, `Esfriando`; senão, `Estavel`. Histórico vazio: médias `0,0` (mesma convenção de `MediaMovel`), tendência `0,0`/`Estavel`.

Exemplo dos testes: temperaturas `20, 21, 22, 23` → média 21,5 °C, tendência `22,5 − 20,5 = +2,0 °C` (`Aquecendo`); série inversa dá −4,0 °C (`Esfriando`) e série constante dá 0 (`Estavel`).

Os nomes antigos `sensacaoTermica()` e `pontoOrvalho()` continuam existindo como wrappers das funções novas. No firmware, `resumo()` já imprime sensação/orvalho pelas funções novas e o sketch imprime uma segunda linha de Serial com médias e tendência do `HistoricoClima`.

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
ok: indice calor 32C/70% ~ 40.9C (tabela)
ok: indice calor 32C/70% = 40.4C (Rothfusz)
ok: indice calor umidade <40% = T
ok: indice calor temp baixa = T
ok: sensacaoTermica = indiceCalorC (compat)
ok: indice calor sobe com umidade
ok: indice calor NaN = NaN
ok: orvalhoC 25C/50% ~ 13.9C
ok: orvalhoC saturado = T
ok: orvalho umidade 0 = NaN
ok: orvalho umidade >100 = NaN
ok: pontoOrvalho = pontoOrvalhoC (compat)
ok: historico media temperatura
ok: historico media umidade
ok: historico tendencia serie crescente
ok: historico aquecendo
ok: nome tendencia AQUECENDO
ok: historico tendencia serie decrescente
ok: historico esfriando
ok: historico estavel
ok: historico janela deslizante
ok: historico vazio = 0/estavel
ok: historico ignora leitura invalida

42/42 testes passaram.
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
