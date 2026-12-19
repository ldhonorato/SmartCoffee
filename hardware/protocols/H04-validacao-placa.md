# H04 / issue #7 — Montagem e validação da placa com cargas de teste

**Pré-requisitos:** PCB revisada (#6); análise de risco (#4). **Sem aquecedor real e sem rede elétrica nas saídas**: usar cargas de teste (resistor/lâmpada de baixa tensão, LED + resistor) e fonte com limite de corrente.

## Instrumentos
Multímetro, osciloscópio (2 canais), fonte limitada; registrar modelo e calibração.

## Procedimento
1. Inspeção visual e de soldas; continuidade/curto entre trilhos antes de energizar.
2. Energizar com limite de corrente; medir trilhos de alimentação em repouso e com Wi-Fi ativo (pico).
3. **Boot:** canal 1 na alimentação, canal 2 em cada saída (heater, pump) — capturar ligar, reset pelo botão EN, gravação via USB e queda de alimentação. Critério: saída nunca ativa.
4. Gravar firmware **com** `COFFEE_ENABLE_ACTUATORS` e pinos revisados, mas **sem** `Calibration.h` aprovado: confirmar que o preparo falha na pré-verificação sem acionar saídas.
5. Firmware de bancada (branch de teste) comandando `setHeater`/`setPump` em 0 %, 50 % e 100 %: medir período/tempo ligado (janela 1 s e 100 ms), polaridade e corrente na carga.
6. `allOff()` durante saída ativa: medir tempo até desligar.
7. Entradas: bounce do botão no osciloscópio; pulsos do sensor de vazão com gerador; nível de água aberto/fechado.

## Registro
Tabela de medições + oscilogramas anexados à issue. Este ensaio **não libera** aquecimento real (ver S04).
