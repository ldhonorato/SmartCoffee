# Verificação da preparação — 11/12/2026

- Compilação ESP32 via PlatformIO Core 6.2.0: **aprovada**. Plataforma Espressif32 6.10.0, Arduino ESP32 2.0.17; alvo preservado `esp32doit-devkit-v1`. RAM: 21.464 bytes (6,6%); flash: 267.177 bytes (20,4%).
- Empacotamento LittleFS (`pio run -d firmware -t buildfs`): **aprovado**, inclui index.html, style.css e app.js.
- Contratos C++ da base inerte (`sh scripts/test-host.sh`): **aprovados**, compilação com warnings tratados como erros.
- Publicador (`python3 scripts/test_publish_backlog.py`): **4 testes aprovados**, API em memória: prévia sem escrita, reexecução sem duplicação preservando edições/estado, ambiguidade sem escrita e reparação das referências de dependências.
- Backlog offline: **35 issues, 9 milestones, 10 labels**, campos obrigatórios e dependências válidas/sem ciclos.
- Publicação GitHub: **35 issues e 9 milestones conferidos via API**, com labels, dependências resolvidas e nenhum responsável atribuído.
- Verificação de whitespace (`git diff --check`): aprovada.

## Particularidades do ambiente

O SDK padrão macOS 27.0 desta máquina apresentou incompatibilidade no linker (`unknown architecture arm64e.x1`). Os testes de host passaram com o SDK 26.5 já instalado, sem alterar a configuração global:

```sh
SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk sh scripts/test-host.sh
```

Esse caminho é específico desta máquina; em ambientes com toolchain compatível, usar o comando normal. PlatformIO precisou de acesso autorizado ao cache em `~/.platformio`, fora do workspace.

## Limites da verificação histórica (11/12/2026)

Nenhum teste físico ou gravação de placa foi realizado naquela verificação. Naquele momento, os requisitos funcionais ainda não haviam sido implementados. CI foi configurada, mas não executada no GitHub. A publicação das tarefas foi concluída via GitHub CLI após autenticação. A publicação das issues não envia o código: o push do commit permanece separado. Ver [publicação](github-setup.md).

## Atualização RF01 — 16/12/2026

- `WifiManager` cobre AP protegido, modo AP+STA, scan assíncrono, timeout de conexão/scan, tratamento de falhas e reconexão com recuo progressivo.
- `sh scripts/test-host.sh`: **aprovado após as correções**. Os testes do `WifiManager` usam `FakeDriver` e verificam scan concluído e seus resultados, falha ao iniciar, falha durante polling, timeout com resultado tardio, adiamento de conexão durante scan, autenticação, rede ausente, timeout e reconexão após queda.
- A falha ao iniciar AP/scan agora é diferenciada de configuração inválida ou operação ocupada (`Result::Failed`). Resultados parciais são descartados em falha/timeout.
- A compilação PlatformIO do firmware e o empacotamento LittleFS **não foram executados nesta atualização** porque PlatformIO não está instalado no ambiente utilizado.
- Testes em placa e medição real de `maxGapUs` continuam pendentes. A persistência NVS também continua pendente da dependência N01 (#10); não declarar RF01 integralmente concluído até comprovar esses itens.

## Roteiro de bancada RF01

Monitor: `pio device monitor -d firmware --filter send_on_enter`. Comandos de diagnóstico somente leitura: `scan` e `status` (`maxGapUs` é o maior intervalo do loop desde o último `status`). Provisionamento por UART foi removido; configure rede exclusivamente pela UI HTTP autenticada. O scan serial informa apenas a quantidade de redes e não imprime SSIDs.

| Caso | Esperado | Resultado / maxGapUs |
|---|---|---|
| AP sem e com senha | recusa sem senha; exige senha quando ativo | pendente |
| Scan | lista redes sem travar o loop | pendente |
| Rede ausente | erro=1 (NotFound) e nova tentativa | pendente |
| Senha errada | erro=2 (AuthFailed) e nova tentativa | pendente |
| Sem resposta/DHCP | erro=3 (Timeout) em 15 s | pendente |
| Desligar e religar roteador | erro=4 (Lost), depois reconecta | pendente |


## API HTTP/LittleFS — RF01 / issue #12 — 17/12/2026

- Implementado `WebServer` com assets permitidos (`/`, `/index.html`, `/app.js`, `/style.css`) via LittleFS e rotas `/api/v1/network/scan`, `/api/v1/network/config` e `/api/v1/network/status`.
- Autorização: proposta Bearer token independente da senha AP (`COFFEE_WEB_TOKEN`, 32–128 caracteres, em `Secrets.h` ignorado pelo Git); API restrita à interface AP e Host IP literal; assets públicos também restritos ao AP; todos os métodos mutáveis exigem Origin explícito same-origin; sem CORS. A decisão S03 está registrada em `docs/interfaces.md`: papel único `operator` via Bearer, aplicado também às futuras rotas de comandos.
- Entrada: `PUT` limitado a 256 bytes via callback raw do Arduino WebServer, requer Content-Length decimal e `application/json`, e usa parser estrito para duas strings (`ssid`, `password`), rejeitando JSON malformado, UTF-8 inválido, chave duplicada/desconhecida, tamanho excessivo e parâmetros fora do contrato. Respostas não ecoam credenciais. `CORE_DEBUG_LEVEL=0` desativa logs do core; o corpo de configuração não passa pelo parser genérico que o registra.
- Interface web permite informar token, consultar status, executar scan assíncrono e agendar conexão. Token fica em memória da página; senha STA é limpa do campo ao finalizar.
- `sh scripts/test-host.sh`: **aprovado** (contratos, `WifiManager`, `WebServer`, assets, interface e política de segredos). Testes HTTP cobrem status autorizado, bearer ausente/incorreto, origem externa, acesso por STA, métodos/rotas inválidos, scan `202`/`200`, escaping de SSID, configuração válida, JSON malformado/duplicado/tipo incorreto/UTF-8 inválido, Content-Length inválido, excesso de 256 bytes, Content-Type, senha inválida e guarda de origem para POST/PUT/PATCH/DELETE.
- Não foi possível executar `pio run -d firmware` nem `pio run -d firmware -t buildfs`: PlatformIO não está instalado neste ambiente. A compilação do adaptador Arduino ESP32 (incluindo os callbacks `HTTPRaw`) e o empacotamento LittleFS ainda precisam ser confirmados com PlatformIO.
- Não houve ensaio físico. Medir `maxGapUs` com requests lentas/concorrentes e clientes que enviam corpo lentamente, confirmar o Host/IP de destino observado pelo ESP32 e validar `LittleFS` na placa. O servidor usado é o `WebServer` síncrono do core Arduino; seu parser pode esperar pela rede por até 5 s. Não declarar latência aprovada sem ensaio.
- `PUT /network/config` agenda a conexão, mas não persiste credenciais; `ConfigStore` permanece `NotImplemented` até a issue #10.


## Formulário web Wi-Fi — RF01 / issue #13 — 17/12/2026

- Atualizada a página LittleFS com fluxo de scan e seleção por rádio, entrada manual de SSID, credencial de rede protegida/aberta, alternância de visibilidade da senha, indicadores de progresso e mensagens de falha/sucesso da conexão.
- A UI consulta o status após `202 Accepted`: esse código representa apenas uma configuração agendada. O polling termina ao receber estado conectado, erro `last_error` ou limite de consultas; erros de autenticação, rede não encontrada, timeout, perda de link e driver são apresentados em português.
- Acessibilidade: `label` explícitos, `fieldset`/`legend`, link de salto, foco visível, mensagens `aria-live`/`role=status` e `role=alert`, controles com altura mínima de toque e layout responsivo até viewport móvel estreito; respeita `prefers-reduced-motion`.
- Privacidade: token e senha não usam `localStorage`, `sessionStorage` ou `console`; a senha é apagada do campo depois do envio, inclusive em caso de resposta recusada. A senha de rede aberta é enviada vazia.
- `node --test scripts/test-web-ui.mjs`: **7 testes aprovados**, com DOM/fetch simulados para scan, seleção, envio protegido/aberto, validação recusada, autenticação Wi-Fi incorreta durante polling, sucesso de conexão e ausência de persistência/logs. `sh scripts/test-host.sh` integra essa suíte.
- Não foram realizados ensaios com ESP32/AP reais, telefone físico ou leitor de tela. Permanecem pendentes a compilação PlatformIO e o teste de viewport/teclado/leitor de tela em dispositivo real; ver roteiro em `docs/test-plan.md`. A dependência #12 ainda está aberta e não possui PR publicado; esta interface assume o contrato API descrito em `docs/interfaces.md`.


## Autorização e segredos — RF01/RF03/RF05 / issue #23 — 17/12/2026

- Definido papel único `operator`, com Bearer por dispositivo, distinto da senha WPA2 do AP. A API exige interface AP + Host IP literal + token; toda mutação (POST/PUT/PATCH/DELETE) também exige Origin explícito same-origin. A guarda ocorre antes do roteamento das rotas `/api/`.
- Console UART removido como caminho alternativo de provisionamento. Agora aceita somente `scan` e `status` para diagnóstico, sem persistir configuração nem imprimir SSID, token ou senha; o buffer de comando é limpo ao fim de cada linha.
- Senha STA fica somente no corpo JSON; token, somente no cabeçalho Authorization. Não aceitar segredos em URL/query, resposta ou log. `Secrets.h` permanece fora do Git; `Secrets.example.h` tem valores vazios. HTTP segue sem TLS e requer AP isolado.
- `sh scripts/test-host.sh`: **aprovado**, incluindo testes de origem ausente/externa para todos os métodos mutáveis, bearer ausente/incorreto, token em query string, carga inválida e verificação estática do canal serial/logs.
- Rotas de receita/preparo ainda não existem; os testes confirmam que pedidos não autorizados para caminhos de comando são recusados antes do roteador e que pedidos autorizados continuam `404` até a implementação funcional. Compilação ESP32/PlatformIO e testes de bancada continuam pendentes.


## Resolução das issues em branch — 18/12/2026

Branch `feat/resolve-issues` (a `main` não foi alterada).

- `sh scripts/test-host.sh` (g++ 13.3, C++11, `-Werror`): **aprovado** — scaffold, Wi-Fi, API de rede, domínio, preparo com simulador e API de receitas/preparo; 18 testes Node (Wi-Fi, editor de receitas, painel); política de segredos e isolamento dos testes.
- `EXTRA_CXXFLAGS="-fsanitize=address,undefined" sh scripts/test-host.sh`: **aprovado**, sem erros de memória ou comportamento indefinido.
- `python3 scripts/test_analysis.py`: **6 testes aprovados** (ajuste FOPDT, repetibilidade, rejeição de dados, calibração de vazão, densidade da água).
- **Não executado:** `pio run -d firmware` e `buildfs` — o registro de pacotes do PlatformIO estava bloqueado neste ambiente. Os arquivos específicos de ESP32 alterados (`main.cpp`, adaptador do `WebServer`, `Esp32Preferences`, `LittleFsRecipeStorage`, `Esp32Gpio.h`) passaram apenas por checagem de sintaxe contra stubs locais das APIs do core Arduino 2.0.x, o que **não** substitui a compilação real. Rodar a CI/PlatformIO antes do merge; pontos de atenção: assinatura de `RequestHandler` (core 2.0.17) e `attachInterruptArg`.
- Nenhum ensaio físico. Issues de hardware, mecânica e ensaio receberam protocolos, checklists e scripts de análise, mas seguem dependentes de trabalho em bancada.
