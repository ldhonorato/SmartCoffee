# Integração do protótipo e orçamento temporal (I01 / issue #33)

**Estado: composição de firmware implementada; integração física e medições pendentes.**

## Composição (firmware/src/main.cpp)

| Módulo | Implementação no boot | Condição para o real |
|---|---|---|
| Atuadores | `SimulatedActuators` (recusa `arm`) | pinos heater/pump revisados + build com `-DCOFFEE_ENABLE_ACTUATORS` → `GpioActuators` |
| Sensores | `SimulatedSensors` (inválido) | pinos flow/waterLevel → `HardwareSensors`; temperatura exige implementar `TemperatureProbe` para o sensor escolhido em #3 |
| Interface local | sem botão (`begin` → NotImplemented) | pino networkReset (e statusLed) |
| Limites/sintonia | `configured=false` | `Calibration.h` aprovado (D5) |

Sem todas as condições, um preparo iniciado pela API termina em `Error` na pré-verificação sem energizar saídas — comportamento esperado e testado.

## Ordem do laço cooperativo

1. `loopMonitor.record(micros())`
2. `brew->tick(now)` — leitura de sensores, supervisor, controle, `actuators.tick`
3. `wifi().tick(now)` e gravação NVS pendente (somente após conexão nova)
4. `webServer().tick(now)` — **pode bloquear** com clientes lentos (core síncrono)
5. `localUi->tick(now)` — debounce, eventos e LED
6. `serialConsoleTick` — diagnóstico (`status` imprime `maxGapUs`)

O controle não depende da rede (RF03): a perda do Wi-Fi não altera os passos 1–2.

## Orçamento temporal — procedimento de medição

Métricas: `loop.max_gap_us`/`loop.mean_gap_us` em `GET /api/v1/status` e `maxGapUs` no console (zera a cada `status`).

| Cenário | Como provocar | Registrar |
|---|---|---|
| Base | preparo simulado sem cliente web | max/mean |
| Polling do painel | painel aberto com monitoramento (1 Hz) | max/mean |
| Cliente lento | `curl --limit-rate 50 ...` em PUT de receita; conexão TCP aberta sem enviar corpo | max (espera até 5 s do core) |
| Gravação de receita | POST/PUT/DELETE repetidos | max durante escrita LittleFS |
| Gravação NVS | conectar a nova rede | max |
| Scan Wi-Fi | `GET /network/scan?refresh=1` | max |
| Desconexão | desligar roteador durante preparo | max e continuidade do preparo |

**Orçamento proposto (a aprovar após #25):** o intervalo máximo entre ticks deve ser menor que (a) `maxSampleAgeMs` do supervisor menos o período de amostragem e (b) a janela de modulação do aquecedor (1 s). Se algum cenário exceder, justificar concorrência (D8): mover `webServer().tick` para tarefa própria de menor prioridade **ou** colocar sensores+supervisor+atuadores em tarefa de maior prioridade com acesso protegido ao `BrewController` (mutex) — documentar a escolha e repetir as medições.

## Montagem reproduzível (a preencher)
Checklist: revisão de hardware (#5–#7), mecânica (#9), proteções (#24), versões (commit do firmware, `Calibration.h`, revisão da PCB), fotos e registro de cabos/conectores.

## Registro de medições
| Data | Commit | Cenário | max_gap_us | mean_gap_us | Preparo concluído? | Observações |
|---|---|---|---|---|---|---|
