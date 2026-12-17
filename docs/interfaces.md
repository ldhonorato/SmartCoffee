# Contratos iniciais

Contratos iniciais e decisões de implementação. Alterações devem atualizar este documento e os consumidores na mesma PR.

## Interfaces C++

Todos os tipos estão em `firmware/include/coffee`; métodos incompletos retornam `NotImplemented`, salvo o supervisor, que retorna `Unsafe`. Métodos de saída por referência só são válidos após `Ok`. Os ticks vazios não realizam trabalho.

| Contrato | Métodos / responsabilidade |
|---|---|
| BoardConfig | GPIOs centralizados; `-1` significa não atribuído, nunca passar ao driver |
| ConfigStore | load, save, resetNetwork; segredos somente no dispositivo |
| WifiManager | begin, scan, connect, tick; resultado assíncrono em scanStatus/scanResults; situação em state/lastError/apActive |
| WebServer | begin, tick; servir LittleFS e API de rede, adaptar HTTP para serviços, sem controle direto de GPIO |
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

## API JSON (prefixo /api/v1)

| Método e rota | Entrada / resposta |
|---|---|
| GET /api/v1/network/scan | inicia scan quando `Idle`; devolve `202` enquanto executa e `200` com até 20 redes após concluir. `?refresh=1` inicia nova busca. Nunca devolve senhas. |
| PUT /api/v1/network/config | JSON `{ "ssid": "...", "password": "..." }`; agenda conexão e devolve `202`, sem persistir até a implementação NVS da issue #10. Senha vazia só é válida para rede aberta; a resposta não ecoa nenhum campo. |
| GET /api/v1/network/status | modo AP+STA, estado STA, conexão e erro; nunca devolve SSID ou credenciais. |

### Autorização e limites HTTP (proposta implementada para ratificação em S03 / issue #23)

- Os assets `GET /`, `/index.html`, `/app.js` e `/style.css` são públicos, mas servidos somente quando a conexão chega pela interface AP e o Host corresponde ao IP literal do AP, permitindo abrir a tela de autenticação sem expor a UI na STA. Nenhum asset contém credencial.
- A issue #23 estabelece critérios de autorização, mas não fixa um protocolo. Para esta implementação, foi adotado como proposta um `Authorization: Bearer <COFFEE_WEB_TOKEN>` para todas as rotas `/api/v1/network/*`, inclusive scan e status; a revisão de S03 deve ratificar explicitamente essa escolha. O token é distinto da senha WPA2 do AP, deve ter de 32 a 128 caracteres imprimíveis e é provisionado fora do Git em `firmware/include/coffee/config/Secrets.h` (`COFFEE_WEB_TOKEN`).
- A API só aceita conexões recebidas pela interface AP, com `Host` igual ao IP literal do AP. `PUT` também exige `Origin` exatamente same-origin (`http://<IP-AP>`). Um `Origin` divergente é recusado; GET pode omitir Origin em navegadores, mas continua exigindo Bearer, Host/IP do AP e interface AP. Não há CORS habilitado.
- O navegador mantém o token apenas em memória; não usa URL, localStorage, sessionStorage, logs ou corpo de resposta para transportá-lo. O formulário envia a senha STA apenas no corpo JSON de `PUT`; ela é limpa do campo ao terminar e não é impressa no console.
- O corpo de configuração é limitado a 256 bytes; requer `Content-Length` decimal explícito e `Content-Type: application/json`. O endpoint usa callback raw do `WebServer` para acumular no máximo 256 bytes; o limite é verificado antes de aceitar o corpo, evitando o parser genérico que materializa e registra o JSON em log verbose. O parser aceita apenas um objeto com `ssid` e `password` string, rejeitando campos ausentes/desconhecidos/duplicados, tipos incorretos, escapes inválidos, UTF-8 inválido e lixo final. SSID: 1–32 bytes; senha: vazia ou 8–63 bytes (validação de `WifiManager`).
- Respostas API usam `application/json`; códigos: `200` leitura concluída, `202` scan/conexão aceita, `400` JSON/Content-Length inválido, `401` Bearer ausente/incorreto, `403` origem/interface/Host recusado, `404` rota inexistente, `405` método incorreto, `413` corpo excessivo, `415` mídia não suportada, `422` SSID/senha fora do contrato, `409` operação ocupada e `503` driver/scan/autorização indisponível.
- O core Arduino registra valores de cabeçalhos/corpos em nível verbose. `CORE_DEBUG_LEVEL=0` desativa logs do core no build; o handler raw impede que o JSON de configuração passe pelo parser que registra `Plain: ...`. O código da aplicação não registra token, SSID ou senha.
- HTTP simples não protege contra captura de tráfego por um participante já conectado ao AP. Usar o AP WPA2 dedicado, token único por dispositivo e não compartilhar a rede de configuração. TLS não faz parte desta entrega.
- `PUT /api/v1/network/config` agenda conexão em RAM; armazenamento persistente permanece dependente de NVS/#10. A camada usa o servidor HTTP síncrono do core Arduino (`handleClient`), cujo parser tem esperas de rede configuradas em até 5 s; medir latência do laço com clientes lentos em bancada antes de liberar uso em conjunto com controle de preparo.

### Fluxo da interface web — RF01 / issue #13

- O formulário oferece seleção de redes encontradas pelo scan ou entrada manual do SSID. A seleção usa opções de rádio nativas, agrupadas em `fieldset`/`legend`; o scan e a consulta de status anunciam progresso e resultado por regiões `aria-live`.
- Redes protegidas exigem senha de 8–63 caracteres; redes abertas enviam senha vazia. Na entrada manual, a pessoa informa explicitamente quando a rede não possui senha. O nome da rede respeita o limite de 32 bytes UTF-8 do contrato da API.
- Após `PUT /api/v1/network/config` responder `202`, a página consulta `GET /api/v1/network/status` periodicamente até sucesso, erro reportado pelo `WifiManager` ou limite de consulta. `last_error=auth_failed`, `not_found`, `timeout`, `lost` e `driver` são traduzidos em mensagens acionáveis; `202` significa solicitação aceita, não conexão concluída.
- A senha é mantida somente no campo enquanto a pessoa corrige a entrada; ao enviar a configuração, o campo é limpo tanto em sucesso quanto em erro. Não há uso de `localStorage`, `sessionStorage`, cookies ou `console` para guardar/registrar token ou senha. O token também permanece somente na memória da página.
- O HTML usa rótulos explícitos, grupos nativos de formulário, foco visível, link para pular ao formulário, feedback por `role=status`/`role=alert` e controles com alvos de toque adequados ao viewport móvel. Os testes automatizados simulam as respostas HTTP; teclado, leitores de tela, viewport em celular e comportamento no ESP32 ainda devem ser verificados no procedimento de bancada.

### Rotas planejadas ainda não implementadas (RF02–RF04)

| Método e rota | Entrada / resposta pretendida |
|---|---|
| GET /api/v1/recipes | catálogo de receitas |
| POST /api/v1/recipes | receita nova validada |
| GET /api/v1/recipes/{id} | receita completa |
| PUT /api/v1/recipes/{id} | edição validada |
| DELETE /api/v1/recipes/{id} | exclusão (conflito quando em uso) |
| PUT /api/v1/selection | `{ "recipe_id": "..." }` |
| POST /api/v1/brew/start | `{ "recipe_id": "..." }` |
| POST /api/v1/brew/cancel | cancelamento idempotente |
| POST /api/v1/brew/acknowledge | reconhecimento de término ou falha resolvida |
| GET /api/v1/status | campos de monitoramento de RF04 |

Para estas rotas futuras, manter códigos HTTP coerentes (200/201/204, 202, 400, 404, 409, 422 e 503), erros sem ecoar entrada sensível e serialização JSON válida (`NaN`/infinito não são JSON; leitura inválida deve usar validade explícita e valor `null`). Unidades e nomes JSON em snake_case, como no exemplo do README.

NVS para configurações de rede. LittleFS para assets; armazenamento de receitas em LittleFS é proposta a confirmar, com versão de schema e recuperação. Provisionar senha AP individual fora do repositório. Reset físico apaga apenas rede, nunca receitas.
