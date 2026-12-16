# Contratos iniciais

Propostas para revisão pelos alunos. Nenhuma API HTTP está implementada. Alterações devem atualizar este documento e os consumidores na mesma PR.

## Interfaces C++

Todos os tipos estão em `firmware/include/coffee`; métodos incompletos retornam `NotImplemented`, salvo o supervisor, que retorna `Unsafe`. Métodos de saída por referência só são válidos após `Ok`. Os ticks vazios não realizam trabalho.

| Contrato | Métodos / responsabilidade |
|---|---|
| BoardConfig | GPIOs centralizados; `-1` significa não atribuído, nunca passar ao driver |
| ConfigStore | load, save, resetNetwork; segredos somente no dispositivo |
| WifiManager | begin, scan, connect, tick; resultado assíncrono em scanStatus/scanResults; situação em state/lastError/apActive |
| WebServer | begin, tick; adaptar HTTP para serviços, sem controle direto de GPIO |
| RecipeManager | validate, list, load, save, remove, select; validação antes da escrita |
| BrewController | start, cancel, acknowledge, tick, status; início copia receita validada |
| Sensors | read(nowMs); amostra com validade e instante de medição |
| Actuators | setHeater/setPump (duty 0..1), allOff; arbitrar saída com segurança |
| TemperatureController | update(target, sample, now, duty), reset |
| FlowController | update(stage, sample, now, duty), reset; integração de volume por etapa |
| SafetyController | evaluate(sample, now); expandir entradas para estado, limites e deadlines |
| LocalInterface | begin, tick; debounce, eventos e indicação a definir |

`SimulatedSensors.inject` permite fixtures explícitas e mantém o timestamp injetado para testar amostras antigas. `SimulatedActuators` é deliberadamente inerte; uma simulação de planta com registro de comandos será uma entrega dos alunos. Os contratos ainda precisam receber dependências na implementação, sem singletons globais entre módulos.

## Wi-Fi (RF01)

AP e STA ficam ativos juntos. `scan` retorna `Busy` durante outro scan ou uma tentativa de conexão; retorna `Failed` se o driver não conseguir iniciar a operação. Resultados (até 20 redes, sem ocultas) valem com `scanStatus() == Done`; scan expira em 10 s, com timeout verificado antes de aceitar um resultado coletado após o prazo. `connect` valida e agenda a tentativa; `Ok` não significa conectado. A tentativa expira em 15 s e repete com recuo de 5 a 60 s. `begin` retorna `Invalid` para SSID/senha inválidos e `Failed` quando o driver não consegue iniciar o AP. A senha do AP deve ter de 8 a 63 caracteres. Chaves hexadecimais de 64 caracteres não são aceitas.

Senha do AP: copiar `coffee/config/Secrets.example.h` para `Secrets.h` (ignorado pelo Git) e usar um valor único por aparelho antes de gravar. A senha fica no binário: não publicar o firmware compilado com ela.

## Dados e unidades

`Recipe`: id e nome, temperatura em °C, `stageCount` entre 1 e 5, array de cinco `Stage`. Campos excedentes não são etapas ativas. Cada etapa contém volume em mL, vazão em mL/s e espera em segundos. `RecipeLimits.configured=false` indica que os limites ainda não foram aprovados. Não tratar zeros iniciais como limites operacionais válidos. Rejeitar NaN, infinito, campos ausentes, duplicidades e strings excessivas; limites de tamanho serão definidos pelos alunos.

`SensorSnapshot`: temperatura, vazão, volume acumulado, presença de água, validade e timestamp monotônico em ms. A leitura inválida não equivale a temperatura zero real. Definir granularidade de falhas por sensor na implementação dos drivers.

`Status`: estado, falha, amostra, referência térmica, progresso (0..1), índice da etapa (base zero; significativo apenas durante execução). `Fault` e `Result` são enums distintos; erros de operação não devem apagar uma falha ativa. Definir serialização estável por strings.

## API JSON proposta (prefixo /api/v1)

| Método e rota | Entrada / resposta pretendida |
|---|---|
| GET /network/scan | resultado assíncrono das redes, sem senhas |
| PUT /network/config | ssid/password; aceitar tentativa e informar progresso sem bloquear |
| GET /network/status | modo, conexão e erro; nunca credenciais |
| GET /recipes | catálogo de receitas |
| POST /recipes | receita nova validada |
| GET /recipes/{id} | receita completa |
| PUT /recipes/{id} | edição validada |
| DELETE /recipes/{id} | exclusão (conflito quando em uso) |
| PUT /selection | `{ "recipe_id": "..." }` |
| POST /brew/start | `{ "recipe_id": "..." }` |
| POST /brew/cancel | cancelamento idempotente |
| POST /brew/acknowledge | reconhecimento de término ou falha resolvida |
| GET /status | campos de monitoramento de RF04 |

Proposta de códigos: 200/201/204 sucesso, 202 operação aceita, 400 JSON inválido, 404 inexistente, 409 conflito/ocupado, 422 parâmetros fora do contrato, 503 serviço indisponível. Decidir autorização antes de expor mutações. Erro: `{ "error": { "code": "invalid_recipe", "message": "...", "field": "stages" } }`. Não enviar valores NaN como JSON; leitura inválida deve incluir validade explícita e valor `null`. Unidades e nomes JSON em snake_case, como no exemplo do README.

NVS para configurações de rede. LittleFS para assets; armazenamento de receitas em LittleFS é proposta a confirmar, com versão de schema e recuperação. Provisionar senha AP individual fora do repositório. Reset físico apaga apenas rede, nunca receitas.
