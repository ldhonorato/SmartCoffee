# Análise de risco e proteções independentes (S01 / issue #4)

**Estado: proposta para revisão técnica.** A matriz lista modos de falha, a proteção de firmware já implementada e a proteção **independente do firmware** que o hardware deve prover. Valores (temperaturas de corte, correntes de fusível) dependem dos componentes de #3 e devem ser preenchidos e aprovados pela equipe de hardware/segurança. Testes com aquecimento real só após a liberação de #24.

Severidade (S) e probabilidade (P) de 1 a 5; risco = S×P antes das proteções. Preencher P após a seleção de componentes.

| # | Falha | Efeito | S | Proteção no firmware (implementada) | Proteção independente exigida | Verificação |
|---|---|---|---|---|---|---|
| R1 | Aquecedor ligado sem água | superaquecimento, dano, risco de incêndio | 5 | `NoWater` no supervisor; PreCheck exige água | **corte térmico** (termostato bimetálico/fusível térmico) em série com a resistência, montado no corpo aquecido, com religamento manual | ensaio S04 com fonte limitada; inspeção de montagem |
| R2 | Sensor de temperatura desconectado ou travado | controle sem realimentação | 5 | diagnóstico de canal (desconexão, faixa, obsoleta, taxa); `Sensor` retido; saída 0 | corte térmico (R1) | injeção de falha em bancada (#22) |
| R3 | Sobretemperatura por erro de controle | vapor/queimadura | 5 | `OverTemperature` (limite de firmware abaixo do corte); PI saturado | corte térmico com temperatura acima do limite de firmware e abaixo do limite dos materiais | curva térmica (#25) |
| R4 | Firmware travado com saída ligada | aquecimento contínuo | 5 | laço sem bloqueios; LoopMonitor | corte térmico; **watchdog** de hardware/TWDT a definir; estágio que desliga em alta impedância | ensaio de reset/travamento (#7) |
| R5 | Boot/reset/gravação energizam saída | acionamento indevido | 4 | nível inativo escrito antes de `pinMode`; `allOff` no setup | resistores de polarização; pinos fora de strapping (BoardConfig) | oscilograma de boot (#7) |
| R6 | SSR/relé em curto (falha fechada) | aquecimento incontrolável | 5 | não detectável apenas por GPIO; sobretemperatura | corte térmico em série; fusível; opcional: relé de segurança separado comandado por outro sinal | ensaio S04 simulando falha |
| R7 | Bomba sem água/obstruída | dano à bomba, despejo incompleto | 3 | `NoFlow` por estagnação e `Timeout` por etapa | limitação térmica da bomba (se disponível) | calibração a frio (#26) |
| R8 | Vazamento sobre eletrônica | choque, curto | 5 | — | separação física água/eletrônica, invólucro, drenagem (M01) | ensaio a frio (#9) |
| R9 | Falha de isolamento na rede elétrica | choque | 5 | — | isolamento reforçado entre rede e baixa tensão, aterramento das partes metálicas, fusível na entrada, distâncias de isolação na PCB | revisão do esquema/PCB (#5/#6), teste de continuidade de terra |
| R10 | Sobrecorrente na alimentação | aquecimento de trilhas/fios | 4 | — | fusível dimensionado; trilhas/fios para a corrente | revisão #5/#6 |
| R11 | Queda de energia durante preparo | retomada indevida | 3 | boot nunca retoma preparo; estados iniciam em Idle | — | teste (`brew_test` + bancada) |
| R12 | Perda de Wi-Fi durante preparo | perda de supervisão remota | 2 | preparo não depende da rede; botão local cancela | — | teste de integração (#33) |
| R13 | Comando web indevido | acionamento por terceiro | 4 | Bearer + Origin + AP; comandos não via GET | AP WPA2 isolado | testes S03 |
| R14 | Contato com partes quentes | queimadura | 4 | — | barreiras/isolamento térmico (M01) | inspeção mecânica |

## Procedimento de liberação térmica (entrada de #24)

1. Esquema e PCB revisados com R1, R5, R6, R9 e R10 implementados (registro de revisão de #5/#6).
2. Placa montada e validada com cargas de teste (#7): saídas desligadas em boot/reset/queda.
3. Ensaio a frio sem vazamentos (#9).
4. Ensaio do corte térmico independente conforme `protocols/S04-liberacao-termica.md`, com o firmware **impedido** de desligar (ex.: saída forçada externamente por fonte limitada), demonstrando o corte.
5. Registro assinado por responsável de hardware e por revisor de outra equipe, anexado à issue #24. Só então definir `COFFEE_SAFETY_APPROVED`.

Responsáveis: a nomear pelo professor/equipe na revisão desta PR.
