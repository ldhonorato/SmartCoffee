# C02 / issue #26 — Calibração de vazão e volume (a frio)

**Pré-requisitos:** #9 (hidráulica a frio), drivers #20/#21. Água em temperatura ambiente (o script recusa > 40 °C).

## Procedimento
1. Balança com resolução ≤ 0,1 g, recipiente tarado; termômetro da água.
2. Para cada duty da bomba (ex.: 0,2; 0,4; 0,6; 0,8; 1,0) e para níveis de reservatório definidos (cheio, médio, mínimo), acionar por duração fixa (ex.: 20 s) e registrar: `duty`, `duration_s`, `pulses` (contador do firmware), `mass_g`, `water_temp_c`.
3. Repetir cada ponto 3 vezes. Registrar também o menor duty com escoamento observável.

## Análise
```sh
python3 scripts/calibrate-flow.py dados/vazao.csv
```
Saídas: pulsos/mL com incerteza (u e U95, k=2), maior resíduo relativo, reta vazão × duty, vazão com duty 1 e duty mínimo. Comparar resultados entre níveis de reservatório; se divergirem acima da tolerância, documentar e usar o controle em malha fechada de vazão (já implementado) com o pior caso.

## Saídas a aprovar
`COFFEE_FLOW_SENSOR_PULSES_PER_ML`, `COFFEE_FLOW_SENSOR_MAX_PLAUSIBLE_ML_S`, `COFFEE_FLOW_AT_FULL_DUTY_ML_S`, `COFFEE_FLOW_MIN_DUTY`, `COFFEE_FLOW_VOLUME_TOLERANCE_ML`, limites de volume/vazão das receitas e ganhos `COFFEE_FLOW_KP/KI` (iniciar com feedforward puro, KP/KI pequenos, validar no simulador). Verificação final: dispensar volumes-alvo variados e comparar com a balança (erro dentro da tolerância aprovada).
