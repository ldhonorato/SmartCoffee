# Registro de decisões de arquitetura (F01 / issue #1)

Cada decisão tem estado e responsável. **Proposta** = implementada nesta base e aguardando revisão das equipes; **Pendente** = depende de ensaio ou hardware. O professor/equipe nomeia os responsáveis na revisão do PR; esta base não atribui pessoas. Nenhum pino, componente, limite ou tolerância foi inventado: todos permanecem bloqueados até aprovação.

| # | Decisão | Estado | Responsável |
|---|---|---|---|
| D1 | Limites de strings | Proposta | Firmware |
| D2 | Relógio e tempo | Proposta | Firmware |
| D3 | Eventos e estado observável | Proposta | Firmware |
| D4 | Injeção de dependências | Proposta | Firmware |
| D5 | Aprovação de limites, segurança e calibração | Proposta | Firmware + Hardware + Segurança |
| D6 | Persistência (rede e receitas) | Proposta | Firmware |
| D7 | Autorização web | Proposta (S03/#23) | Segurança |
| D8 | Concorrência | Proposta, revisar após #33 | Integração |
| D9 | Contrato JSON | Proposta | Firmware + Frontend |
| D10 | Interface física | Proposta, depende de #3 | Hardware + Firmware |
| D11 | Componentes e pinagem | **Pendente** (#3) | Hardware |
| D12 | Limites, tolerâncias e sintonia | **Pendente** (#24/#25/#26) | Hardware + Segurança |

## D1 — Limites de strings
Bytes UTF-8, validados no firmware e espelhados na UI: id de receita 1–32 bytes `[a-z0-9][a-z0-9_-]*` (seguro em URL, sem escape); nome 1–48 bytes, UTF-8 válido, sem caracteres de controle; SSID 1–32 bytes; senha Wi-Fi vazia ou 8–63 bytes; token 32–128 ASCII imprimíveis. Strings JSON são limitadas a 64 bytes no parser. Máximo de 16 receitas e 5 etapas. Constantes em `models/Types.h`.

## D2 — Relógio e tempo
Todos os módulos recebem `nowMs` (`millis()`, `uint32_t`) no `tick`/`update`; nenhum lê o relógio diretamente. Durações são calculadas por diferença sem sinal (`now - since`), correta através do overflow de ~49,7 dias. Prazos são comparados com `>=` sobre a diferença. Testes cruzam o overflow (`brew_test`, `domain_test`). Amostras carregam o instante de **aquisição** (`sampledAtMs`), não o de leitura.

## D3 — Eventos e estado observável
Sem barramento de eventos. Comandos são chamadas síncronas com `Result`; o estado é observado por consulta (`BrewController::status()`, `WifiManager::state()`). A interface local devolve `ButtonEvent` do `tick`. Falhas (`Fault`) e erros de operação (`Result`) são tipos distintos; uma falha retida nunca é apagada por um erro de operação. Serialização estável em snake_case (`resultName`, `brewStateName`, `faultName`).

## D4 — Injeção de dependências
Construtores recebem referências às interfaces (`Sensors`, `Actuators`, `NvsBackend`, `RecipeStorage`, `WifiDriver`, `DigitalInput/Output`, `PulseSource`). Não há singletons entre módulos; `main.cpp` é o único ponto de composição. Só fronteiras de hardware/armazenamento são polimórficas. Doubles de teste ficam em `firmware/test/sim`.

## D5 — Aprovação de parâmetros
`RecipeLimits`, `SafetyLimits`, `TemperatureTuning`, `FlowTuning` e `FlowSensorCalibration` têm `configured=false` por padrão; nesse estado receitas não são aceitas e o preparo não energiza nada. Valores aprovados entram por `coffee/config/Calibration.h` (modelo em `Calibration.example.h`), um grupo por macro `*_APPROVED`, citando o relatório do ensaio. Limites incoerentes (NaN, mínimo > máximo) continuam bloqueando. Atuadores reais exigem ainda `COFFEE_ENABLE_ACTUATORS` e pinos revisados.

## D6 — Persistência
Rede: NVS (`Preferences`, namespace `coffee-net`), esquema v1 com CRC-32; o CRC é removido antes e gravado por último, então gravação interrompida é detectada; só credenciais que conectaram são gravadas. Receitas: LittleFS, arquivo `/recipes.json` com cabeçalho `coffee-recipes v1 <crc>`; gravação em `/recipes.tmp`, verificação, `/recipes.json` → `/recipes.bak`, `/recipes.tmp` → `/recipes.json`; carga tenta principal → temporário → backup. Reset físico apaga só o namespace de rede.

## D7 — Autorização web
Papel único `operator` por Bearer de dispositivo, aplicado a todas as rotas `/api/` antes do despacho; mutações exigem Origin same-origin; API só pela interface AP. Detalhes em `interfaces.md`.

## D8 — Concorrência
Laço cooperativo único, sem tarefas FreeRTOS próprias. O ISR de pulsos de vazão só incrementa um contador atômico. O servidor HTTP do core é síncrono e pode bloquear o laço com clientes lentos; o `LoopMonitor` mede o maior intervalo (exposto em `/api/v1/status` e no console). Critério para introduzir uma tarefa: intervalo máximo medido em #33 acima do orçamento aprovado (ver `integration.md`).

## D9 — Contrato JSON
Nomes snake_case com unidade no sufixo (`temperature_c`, `volume_ml`, `flow_ml_s`, `wait_s`). Leituras inválidas são `null`, nunca `0`; `NaN`/infinito não são emitidos. Erros: `{"error":{"code":"...","field":"...","reason":"..."}}`, com `field`/`reason` do esquema do servidor, sem ecoar entrada.

## D10 — Interface física
Um botão e um LED. Pressão curta: cancela preparo ativo ou reconhece Completed/Cancelled/Error. Pressão longa (5 s, configurável): apaga a rede salva e volta ao modo AP, sem tocar nas receitas. Botão já pressionado no boot é ignorado até ser solto. Debounce de 50 ms sem `delay()`. Padrões do LED em `LocalInterface.h`.

## D11 — Componentes e pinagem (pendente)
Seleção na issue #3 conforme `hardware/interfaces.md`. `BoardConfig` só aceita pinos que passam pelas regras do ESP32 (verificação em compilação).

## D12 — Limites, tolerâncias e sintonia (pendente)
Definidos pelos protocolos de `hardware/protocols/` com `scripts/analyze-thermal.py` e `scripts/calibrate-flow.py`.
