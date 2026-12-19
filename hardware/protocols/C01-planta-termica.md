# C01 / issue #25 — Caracterização da planta térmica

**Pré-requisito:** liberação S04 (#24). Supervisor de firmware habilitado com limite provisório aprovado em S04.

## Ensaio em degrau
1. Condições fixas e registradas: volume de água no reservatório, temperatura ambiente e inicial, tensão de rede, posição do sensor.
2. Registrar a 1 Hz ou mais: `time_s`, `temperature_c` (sensor do firmware) e, se possível, termopar de referência; `heater_duty`.
3. Manter duty 0 por pelo menos 20 s, aplicar degrau (ex.: 0,5 e 1,0 em ensaios separados) e manter até regime (≥ 4 constantes de tempo) **ou** até o limite provisório de temperatura — o que vier primeiro.
4. Repetir cada condição pelo menos 3 vezes.

## Análise
```sh
python3 scripts/analyze-thermal.py dados/degrau_1.csv dados/degrau_2.csv dados/degrau_3.csv
```
O script ajusta FOPDT (K, τ, L), mostra RMSE, média ± desvio e sugere ganhos PI (SIMC). Se o ensaio não atingir regime, o script avisa: usar degrau menor ou registrar a limitação.

## Saídas a aprovar
- Faixa operacional de temperatura (`COFFEE_LIMIT_MIN/MAX_TEMPERATURE_C`) e tolerância de temperatura (`COFFEE_BREW_TEMPERATURE_TOLERANCE_C`).
- Tempo máximo de aquecimento (`COFFEE_BREW_MAX_HEATING_MS`) com margem sobre o pior caso medido.
- Ganhos iniciais `COFFEE_THERMAL_KP/KI`, validados primeiro no simulador (ajustar `PlantParameters` aos valores medidos em `firmware/test/sim`) e depois em ensaio de degrau de referência (sobressinal, tempo de acomodação, erro em regime).
- Incerteza do sensor frente ao termopar em pelo menos 3 pontos.

Anexar dados brutos (CSV), saída do script, gráficos e a revisão. Atualizar `docs/decisions.md` (D12).
