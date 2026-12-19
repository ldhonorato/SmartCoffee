# Seleção de componentes e mapa de interfaces (H01 / issue #3)

**Estado: pinagem do protótipo informada pela equipe em 18/12/2026 (tabela abaixo); BOM e revisão pendentes.** Calibração preliminar da bomba: 50 % → 300 mL em 44,47 s; 80 % → 300 mL em 40,295 s; mínimo 40 % (vazão ≈ 5,58 + 2,33·duty mL/s, faixa útil ≈ 6,5–7,9 mL/s). Este documento define o que precisa ser decidido, as regras que o firmware já verifica e as tabelas a preencher. Nenhum componente ou GPIO foi escolhido aqui. Ao preencher, atualizar `firmware/include/coffee/config/BoardConfig.h` na mesma PR; a pinagem é verificada em compilação por `boardConfigValid`.

## 1. Interfaces exigidas pelo firmware

| Função | Interface no firmware | Requisitos para a escolha do componente |
|---|---|---|
| Temperatura da água | `TemperatureProbe::sample()` → °C + instante de aquisição | faixa ≥ 0–110 °C; resolução ≤ 0,5 °C; detecção de desconexão (leitura de erro ou falha de comunicação); tempo de conversão compatível com `maxSampleAgeMs` |
| Vazão/volume | `PulseSource` (contador por interrupção) + `FlowSensorCalibration.pulsesPerMl` | saída em pulsos; material para água quente se ficar após o aquecedor; resolução que permita volume mínimo de etapa com erro aceitável |
| Presença de água | `DigitalInput` + `WaterLevelChannel` (polaridade e debounce) | contato seco/sensor digital; circuito aberto (fio rompido) deve significar **sem água** |
| Aquecedor | `DigitalOutput` modulado por janela de tempo (`TimeProportionalOutput`, padrão 1 s) | estágio de potência isolado (ex.: SSR com passagem por zero ou relé) dimensionado para a corrente da resistência; corte térmico independente em série (ver risk-analysis.md) |
| Bomba | `DigitalOutput` modulado (janela padrão 100 ms) — pode ser trocado por PWM LEDC | driver adequado ao tipo de bomba; diodo de roda livre se indutiva; bomba compatível com água quente se aplicável |
| Botão local | `DigitalInput` (pressionado = nível baixo com pull-up, configurável) | não usar pino de strapping |
| LED de estado | `DigitalOutput` | resistor limitador; corrente ≤ limite do GPIO |

## 2. Regras de GPIO do ESP32 clássico (verificadas em `BoardConfig.h`)

| Pinos | Restrição | Uso permitido |
|---|---|---|
| 6–11 | ligados à flash SPI do módulo | nunca |
| 34–39 | somente entrada, sem pull-up/pull-down internos | entradas com resistor externo |
| 0, 2, 5, 12, 15 | strapping: o nível no boot altera modo de boot/tensão da flash (12 é o mais crítico) | evitar; nunca para saídas de potência ou botão |
| 1, 3 | UART0 (console e gravação) | nunca |
| 20, 24, 28–31 | inexistentes no ESP32 clássico | — |

Confirmar no datasheet do **módulo e da placa** escolhidos quais pinos têm cargas ou LEDs que pulsam no boot. Se a placa definitiva não for ESP32 clássico (S3, C3...), estas regras devem ser revisadas antes de qualquer gravação.

## 3. Estado desligado e polaridade

- Toda saída de potência precisa de resistor de polarização que mantenha o estágio **desligado** com o GPIO em alta impedância (boot, reset, gravação, brownout).
- Registrar na tabela abaixo o nível ativo; o firmware usa `heaterActiveHigh`/`pumpActiveHigh` e escreve o nível inativo antes de configurar o pino como saída.
- Medição obrigatória em bancada (#7): saídas desligadas durante boot, reset, gravação e queda de alimentação.

## 4. Tabelas a preencher

### Mapa de pinos

| Sinal | GPIO | Direção | Nível ativo | Pull (interno/externo) | Estado no boot medido | Revisor |
|---|---|---|---|---|---|---|
| heater | 25 (movido do 12, strapping) | saída (SSR/MOSFET, janela 1 s) | alto (a confirmar) | externo (a confirmar) | a medir | |
| pump | 14 | saída PWM LEDC 1 kHz (MOSFET) | alto (a confirmar) | externo (a confirmar) | a medir | |
| temperature | 4 | DS18B20 OneWire | — | 4,7 kΩ para 3V3 (exigido) | — | |
| flow | — (sem sensor; volume estimado) | — | — | — | — | |
| waterLevel | — (sem sensor; ver R1) | — | — | — | — | |
| networkReset | 27 | entrada | baixo (para GND) | pull-up interno | — | |
| statusLed | | saída | | — | | |

### BOM preliminar

| Item | Função | Fabricante/modelo | Faixa/valor | Interface | Alimentação | Datasheet | Justificativa |
|---|---|---|---|---|---|---|---|
| | | | | | | | |

### Orçamento de alimentação

| Trilho | Consumidores | Corrente típica | Pico | Fonte/regulador | Margem |
|---|---|---|---|---|---|
| | | | | | |

## 5. Critério de aceite (#3)

BOM e mapa revisados por outra equipe; todos os GPIOs passam em `boardConfigValid`; estado desligado definido e medido sem carga de potência; atualização de `BoardConfig.h` e de `docs/decisions.md` (D11) na mesma PR.
