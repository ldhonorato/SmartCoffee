# Contratos iniciais

Contratos iniciais e decisões de implementação. Alterações devem atualizar este documento e os consumidores na mesma PR.

## Interfaces C++

Todos os tipos estão em `firmware/include/coffee`; decisões transversais em [decisions.md](decisions.md). Métodos de saída por referência só são válidos após `Ok`. Parâmetros não aprovados (`configured=false`) mantêm saídas em zero e recusam receitas/preparo.

| Contrato | Métodos / responsabilidade |
|---|---|
| BoardConfig | GPIOs centralizados; `-1` = não atribuído; `boardConfigValid` verifica regras do ESP32 em compilação |
| AppConfig / Calibration.h | limites, segurança, sintonia e calibração aprovados (D5) |
| ConfigStore (+NvsBackend) | load (Ok/NotFound/Failed), save (Invalid/Failed), resetNetwork; esquema v1 com CRC |
| WifiManager | begin, scan, connect(config, persisted), forget, tick, takeConfigToPersist |
| WebServer | begin, tick, attach(recipes, brew, loop), handle, preflight (sem efeitos) |
| RecipeManager (+RecipeStorage, RecipeUsage) | begin, validate, create, update, save, load, remove, list, select, selected |
| RecipeCodec | validateRecipe (erro por campo), recipeFromJson, recipeToJson, limitsToJson |
| BrewController | start(recipe, limits), cancel (idempotente), acknowledge, tick, status, recipeInUse |
| Sensors | read(nowMs) → SensorSnapshot; HardwareSensors compõe TemperatureChannel, FlowChannel, WaterLevelChannel |
| Actuators | setHeater/setPump (duty 0..1; Invalid/Unsafe), allOff (prevalece e desarma), arm, tick |
| TemperatureController | update(target, sample, now, duty) PI com anti-windup; reset |
| FlowController | update(stage, sample, now, duty) até o volume; done, fault (NoFlow/Timeout/Sensor); reset por etapa |
| SafetyController | evaluate(sample, now, active), check, trip, acknowledge, enforce; falhas retidas |
| LocalInterface | begin, tick → ButtonEvent, setIndication; `indicationFor(state, wifi)` |
| LoopMonitor | record(micros) → maior/médio intervalo do laço |

`SimulatedSensors`/`SimulatedActuators` continuam inertes (fixtures e fallback sem hardware). A simulação dinâmica com registro de comandos é `firmware/test/sim/PlantSimulator.h`, usada só nos testes de host.

## Wi-Fi (RF01)

AP e STA ficam ativos juntos. `scan` retorna `Busy` durante outro scan ou uma tentativa de conexão; retorna `Failed` se o driver não conseguir iniciar a operação. Resultados (até 20 redes, sem ocultas) valem com `scanStatus() == Done`; scan expira em 10 s, com timeout verificado antes de aceitar um resultado coletado após o prazo. `connect` valida e agenda a tentativa; `Ok` não significa conectado. A tentativa expira em 15 s e repete com recuo de 5 a 60 s. `begin` retorna `Invalid` para SSID/senha inválidos e `Failed` quando o driver não consegue iniciar o AP. A senha do AP deve ter de 8 a 63 caracteres. Chaves hexadecimais de 64 caracteres não são aceitas.

Senha do AP: copiar `coffee/config/Secrets.example.h` para `Secrets.h` (ignorado pelo Git) e usar um valor único por aparelho antes de gravar. A senha fica no binário: não publicar o firmware compilado com ela.

## Dados e unidades

`Recipe`: id, nome, temperatura em °C, `stageCount` 1..5 e array de cinco `Stage` (excedentes zerados e ignorados). Etapa: volume em mL, vazão em mL/s, espera em s. Limites em `RecipeLimits` (D5), incluindo volume total. Rejeita NaN/infinito, campos ausentes/desconhecidos/duplicados, tipos errados e strings fora de D1.

`SensorSnapshot`: temperatura, vazão, volume acumulado desde o boot, presença de água, validade por grandeza (`temperatureValid`, `flowValid`, `waterValid`) e `sampledAtMs` = aquisição mais antiga. Leitura inválida não equivale a zero real.

`Status`: estado, falha, amostra, referência, progresso por volume (0..1), etapa (base zero), contagem de etapas, receita, volume da etapa/total/dispensado, pausa restante e duty das saídas.

## API JSON (prefixo /api/v1)

| Método e rota | Entrada / resposta |
|---|---|
| GET /api/v1/network/scan | inicia scan quando `Idle`; devolve `202` enquanto executa e `200` com até 20 redes após concluir. `?refresh=1` inicia nova busca. Nunca devolve senhas. |
| PUT /api/v1/network/config | JSON `{ "ssid": "...", "password": "..." }`; agenda conexão e devolve `202`. A NVS é gravada após a conexão bem-sucedida. Senha vazia só é válida para rede aberta; a resposta não ecoa nenhum campo. |
| GET /api/v1/network/status | modo AP+STA, estado STA, conexão e erro; nunca devolve SSID ou credenciais. |

### Autorização, comandos e tratamento de segredos (S03 / issue #23)

**Decisão de acesso:** a API local usa um único papel `operator` (portador do token do dispositivo). Não há conta anônima, sessão web, usuário individual nem papéis distintos nesta versão. O token autoriza provisionamento de rede, leitura de status/scan e, quando forem implementadas, operações de receitas, seleção e comandos de preparo. A autorização é aplicada globalmente antes do despacho de qualquer rota `/api/`; adicionar uma rota não pode criar um caminho alternativo sem passar por essa guarda. As rotas RF02–RF04 (receitas, seleção e preparo) seguem esta política.

- Os assets `GET /`, `/index.html`, `/app.js` e `/style.css` são públicos apenas na interface AP e com `Host` igual ao IP literal do AP. Essa exceção permite carregar a tela de login; nenhum endpoint API é público.
- Todas as rotas `/api/v1/*`, inclusive GET de scan/status, exigem `Authorization: Bearer <COFFEE_WEB_TOKEN>`. O token tem 32–128 caracteres imprimíveis, é distinto da senha WPA2 do AP e é provisionado fora do Git em `firmware/include/coffee/config/Secrets.h`. Ele não é aceito em query string, cookie, URL, corpo JSON ou parâmetro de rota.
- A requisição deve chegar pela interface AP e apresentar `Host` igual ao IP literal do AP. `GET` pode omitir `Origin` para compatibilidade com cliente same-origin; se informado, deve corresponder exatamente a `http://<IP-AP>`. Todos os métodos mutáveis (`POST`, `PUT`, `PATCH`, `DELETE`) exigem `Origin` explícito e same-origin. Outros métodos não têm contrato e são recusados. CORS não é habilitado.
- A camada de autenticação valida o tamanho/esquema Bearer e compara o token sem saída antecipada por caractere. Token ausente/incorreto retorna `401`; origem, Host ou interface recusados retornam `403`; token não configurado desabilita a API com `503`. As verificações ocorrem antes de despachar a rota e, para `PUT /api/v1/network/config`, antes de acumular o corpo.
- As futuras rotas de comando (`POST /api/v1/brew/start`, `POST /api/v1/brew/cancel`, `POST /api/v1/brew/acknowledge`, CRUD de receitas e seleção) devem usar o mesmo papel `operator`, manter-se sob `/api/v1/`, declarar métodos explicitamente e passar pela mesma guarda global. Não aceitar comandos via GET. A autorização não substitui validação de estado: o domínio deve continuar rejeitando início em estado incompatível, receita inválida ou condições de segurança não satisfeitas, com resposta `409`/`422` apropriada. As rotas de comando estão implementadas (ver tabela abaixo).
- A requisição de configuração Wi-Fi exige `Content-Type: application/json`, `Content-Length` decimal explícito e corpo até 256 bytes. O parser aceita apenas objeto com `ssid` e `password` string; rejeita campos ausentes/desconhecidos/duplicados, tipo incorreto, escapes/UTF-8 inválidos e lixo final. SSID: 1–32 bytes; senha: vazia ou 8–63 bytes. Respostas não ecoam entrada, SSID de configuração, senha, token ou cabeçalhos.
- **Tratamento de segredos:** o token é enviado somente no cabeçalho `Authorization`; a senha STA, somente no corpo JSON de `PUT /api/v1/network/config`. Ambos ficam fora de URL/query, nomes de arquivo, respostas e logs. Não registrar cabeçalhos, payload, SSID de rede configurada, senha ou token. Respostas de erro contêm códigos genéricos sem detalhes fornecidos pelo cliente. A senha é removida do campo da UI após envio; token e senha não são persistidos pelo navegador.
- `Secrets.h` é local/ignorado pelo Git; `Secrets.example.h` contém apenas valores vazios. Gerar token aleatório forte e senha AP únicos por aparelho; não publicar firmware/binário de produção com essas credenciais. Como o token está compilado no firmware, a extração física do binário pode comprometer o dispositivo; revogar/trocar o token exige gerar novo valor e regravar firmware. Credenciais STA ficam na NVS do aparelho (não criptografada nesta versão; considerar NVS encryption/flash encryption na entrega final).
- O console serial é interface de bancada com acesso físico e somente diagnóstico (`scan`, `status`): não provisiona rede, não inicia preparo e não imprime nomes de redes nem credenciais. O provisionamento remoto é exclusivo da API autenticada. Não conectar a UART de produção a um terminal compartilhado ou não confiável.
- `CORE_DEBUG_LEVEL=0` desativa logs do core Arduino que poderiam registrar cabeçalhos/corpos; `PUT /api/v1/network/config` usa callback raw e valida Bearer/origem antes de acumular bytes. O código de `firmware/src/network` não deve chamar `Serial.print/printf`, `ESP_LOG*` ou equivalentes com dados de requisição/credenciais. Testes verificam a autorização comportamental e uma checagem de política impede a reintrodução de provisionamento/SSID no console serial.
- HTTP é sem TLS. O AP WPA2 e o token restringem o acesso, mas um participante já conectado à rede de gestão pode observar tráfego HTTP. Não usar a rede de gestão como rede compartilhada; TLS e identidade por usuário permanecem fora do escopo desta versão.
- `PUT /api/v1/network/config` agenda a conexão; as credenciais só são gravadas na NVS (#10) depois que a conexão é estabelecida. A camada usa o servidor HTTP síncrono do core Arduino (`handleClient`), cujo parser tem esperas de rede configuradas em até 5 s; medir latência do laço com clientes lentos antes de liberar uso em conjunto com controle de preparo.

### Fluxo da interface web — RF01 / issue #13

- O formulário oferece seleção de redes encontradas pelo scan ou entrada manual do SSID. A seleção usa opções de rádio nativas, agrupadas em `fieldset`/`legend`; o scan e a consulta de status anunciam progresso e resultado por regiões `aria-live`.
- Redes protegidas exigem senha de 8–63 caracteres; redes abertas enviam senha vazia. Na entrada manual, a pessoa informa explicitamente quando a rede não possui senha. O nome da rede respeita o limite de 32 bytes UTF-8 do contrato da API.
- Após `PUT /api/v1/network/config` responder `202`, a página consulta `GET /api/v1/network/status` periodicamente até sucesso, erro reportado pelo `WifiManager` ou limite de consulta. `last_error=auth_failed`, `not_found`, `timeout`, `lost` e `driver` são traduzidos em mensagens acionáveis; `202` significa solicitação aceita, não conexão concluída.
- A senha é mantida somente no campo enquanto a pessoa corrige a entrada; ao enviar a configuração, o campo é limpo tanto em sucesso quanto em erro. Não há uso de `localStorage`, `sessionStorage`, cookies ou `console` para guardar/registrar token ou senha. O token também permanece somente na memória da página.
- O HTML usa rótulos explícitos, grupos nativos de formulário, foco visível, link para pular ao formulário, feedback por `role=status`/`role=alert` e controles com alvos de toque adequados ao viewport móvel. Os testes automatizados simulam as respostas HTTP; teclado, leitores de tela, viewport em celular e comportamento no ESP32 ainda devem ser verificados no procedimento de bancada.

### Receitas, seleção e preparo (RF02–RF04 / issues #17 e #32)

Todas passam pela mesma guarda (AP + Host + Bearer + Origin nas mutações). Corpos JSON com `Content-Type: application/json`; limite de 1024 bytes para receitas e 128 para comandos/seleção. `DELETE` e comandos podem vir sem corpo/Content-Length.

| Método e rota | Entrada / resposta |
|---|---|
| GET /api/v1/limits | `{"configured":bool, "max_stages", "max_recipes", ... faixas quando configurado}` |
| GET /api/v1/recipes | `{"selected":id\|null,"storage":"ok\|recovered\|corrupt","max_recipes","recipes":[receita...]}` |
| POST /api/v1/recipes | receita → `201` receita; `409 recipe_conflict`/`catalog_full`; `422 invalid_recipe` com `field`/`reason`; `503 limits_not_configured`/`storage_failed` |
| GET /api/v1/recipes/{id} | `200` receita; `404 recipe_not_found` |
| PUT /api/v1/recipes/{id} | receita completa com o mesmo id → `200`; `422` (`reason: mismatch`); `404`; `409 recipe_in_use` |
| DELETE /api/v1/recipes/{id} | `200 {"status":"deleted"}`; `404`; `409 recipe_in_use`; remove a seleção se for a selecionada |
| GET /api/v1/selection | `{"recipe_id":id\|null}` |
| PUT /api/v1/selection | `{"recipe_id":"..."}` → `200`; `404`; `400` |
| POST /api/v1/brew/start | `{"recipe_id":"..."}` ou corpo vazio (usa a seleção) → `202` status; `409 brew_busy`/`fault_active`/`no_recipe_selected`; `404`; `422 invalid_recipe`; `503 limits_not_configured` |
| POST /api/v1/brew/cancel | idempotente → `200` status |
| POST /api/v1/brew/acknowledge | `200` status; `409 fault_active` (causa presente) ou `nothing_to_acknowledge` |
| GET /api/v1/status | monitoramento RF04 (abaixo) |

Receita (D9): `{"id","name","temperature_c","stage_count","stages":[{"volume_ml","flow_ml_s","wait_s"}]}`; `stage_count` é opcional na entrada e, se presente, deve igualar o tamanho de `stages`.

Status: `state` (idle, pre_check, heating, dispensing, waiting, completed, cancelled, error), `fault` (none, no_water, sensor, over_temperature, timeout, actuator, no_flow, limits_not_configured), `active`, `recipe_id`, `stage_index` (base zero ou null), `stage_count`, `progress`, `temperature_c` (null se inválida), `target_temperature_c`, `flow_ml_s` (null se inválida), `stage_volume_ml`, `dispensed_ml`, `total_volume_ml`, `wait_remaining_s`, `heater_duty`, `pump_duty`, `sensors{valid, temperature_valid, flow_valid, water_valid, water_present, sampled_at_ms}` e `loop{max_gap_us, mean_gap_us}`.

O adaptador ESP32 usa um único `RequestHandler` para `/api/` e para qualquer método com corpo: `preflight()` (sem efeitos) roda no `RAW_START`, antes de ler o corpo; o comando só executa após o corpo completo. Métodos com corpo fora de `/api/` recebem `405` no `RAW_START`.

NVS para configurações de rede (namespace exclusivo). LittleFS para assets e receitas (esquema v1, D6). Provisionar senha AP individual fora do repositório. Reset físico apaga apenas rede, nunca receitas.
