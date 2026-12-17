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

### Autorização, comandos e tratamento de segredos (S03 / issue #23)

**Decisão de acesso:** a API local usa um único papel `operator` (portador do token do dispositivo). Não há conta anônima, sessão web, usuário individual nem papéis distintos nesta versão. O token autoriza provisionamento de rede, leitura de status/scan e, quando forem implementadas, operações de receitas, seleção e comandos de preparo. A autorização é aplicada globalmente antes do despacho de qualquer rota `/api/`; adicionar uma rota não pode criar um caminho alternativo sem passar por essa guarda. O firmware ainda não implementa as rotas RF02–RF04, portanto a política fica definida, mas não antecipa sua disponibilidade.

- Os assets `GET /`, `/index.html`, `/app.js` e `/style.css` são públicos apenas na interface AP e com `Host` igual ao IP literal do AP. Essa exceção permite carregar a tela de login; nenhum endpoint API é público.
- Todas as rotas `/api/v1/*`, inclusive GET de scan/status, exigem `Authorization: Bearer <COFFEE_WEB_TOKEN>`. O token tem 32–128 caracteres imprimíveis, é distinto da senha WPA2 do AP e é provisionado fora do Git em `firmware/include/coffee/config/Secrets.h`. Ele não é aceito em query string, cookie, URL, corpo JSON ou parâmetro de rota.
- A requisição deve chegar pela interface AP e apresentar `Host` igual ao IP literal do AP. `GET` pode omitir `Origin` para compatibilidade com cliente same-origin; se informado, deve corresponder exatamente a `http://<IP-AP>`. Todos os métodos mutáveis (`POST`, `PUT`, `PATCH`, `DELETE`) exigem `Origin` explícito e same-origin. Outros métodos não têm contrato e são recusados. CORS não é habilitado.
- A camada de autenticação valida o tamanho/esquema Bearer e compara o token sem saída antecipada por caractere. Token ausente/incorreto retorna `401`; origem, Host ou interface recusados retornam `403`; token não configurado desabilita a API com `503`. As verificações ocorrem antes de despachar a rota e, para `PUT /api/v1/network/config`, antes de acumular o corpo.
- As futuras rotas de comando (`POST /api/v1/brew/start`, `POST /api/v1/brew/cancel`, `POST /api/v1/brew/acknowledge`, CRUD de receitas e seleção) devem usar o mesmo papel `operator`, manter-se sob `/api/v1/`, declarar métodos explicitamente e passar pela mesma guarda global. Não aceitar comandos via GET. A autorização não substitui validação de estado: o domínio deve continuar rejeitando início em estado incompatível, receita inválida ou condições de segurança não satisfeitas, com resposta `409`/`422` apropriada. As rotas de comando ainda não estão implementadas.
- A requisição de configuração Wi-Fi exige `Content-Type: application/json`, `Content-Length` decimal explícito e corpo até 256 bytes. O parser aceita apenas objeto com `ssid` e `password` string; rejeita campos ausentes/desconhecidos/duplicados, tipo incorreto, escapes/UTF-8 inválidos e lixo final. SSID: 1–32 bytes; senha: vazia ou 8–63 bytes. Respostas não ecoam entrada, SSID de configuração, senha, token ou cabeçalhos.
- **Tratamento de segredos:** o token é enviado somente no cabeçalho `Authorization`; a senha STA, somente no corpo JSON de `PUT /api/v1/network/config`. Ambos ficam fora de URL/query, nomes de arquivo, respostas e logs. Não registrar cabeçalhos, payload, SSID de rede configurada, senha ou token. Respostas de erro contêm códigos genéricos sem detalhes fornecidos pelo cliente. A senha é removida do campo da UI após envio; token e senha não são persistidos pelo navegador.
- `Secrets.h` é local/ignorado pelo Git; `Secrets.example.h` contém apenas valores vazios. Gerar token aleatório forte e senha AP únicos por aparelho; não publicar firmware/binário de produção com essas credenciais. Como o token está compilado no firmware, a extração física do binário pode comprometer o dispositivo; revogar/trocar o token exige gerar novo valor e regravar firmware. A persistência de credenciais STA ainda depende da issue #10.
- O console serial é interface de bancada com acesso físico e somente diagnóstico (`scan`, `status`): não provisiona rede, não inicia preparo e não imprime nomes de redes nem credenciais. O provisionamento remoto é exclusivo da API autenticada. Não conectar a UART de produção a um terminal compartilhado ou não confiável.
- `CORE_DEBUG_LEVEL=0` desativa logs do core Arduino que poderiam registrar cabeçalhos/corpos; `PUT /api/v1/network/config` usa callback raw e valida Bearer/origem antes de acumular bytes. O código de `firmware/src/network` não deve chamar `Serial.print/printf`, `ESP_LOG*` ou equivalentes com dados de requisição/credenciais. Testes verificam a autorização comportamental e uma checagem de política impede a reintrodução de provisionamento/SSID no console serial.
- HTTP é sem TLS. O AP WPA2 e o token restringem o acesso, mas um participante já conectado à rede de gestão pode observar tráfego HTTP. Não usar a rede de gestão como rede compartilhada; TLS e identidade por usuário permanecem fora do escopo desta versão.
- `PUT /api/v1/network/config` agenda conexão em RAM; armazenamento persistente permanece dependente de NVS/#10. A camada usa o servidor HTTP síncrono do core Arduino (`handleClient`), cujo parser tem esperas de rede configuradas em até 5 s; medir latência do laço com clientes lentos antes de liberar uso em conjunto com controle de preparo.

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
