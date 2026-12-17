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

Monitor: `pio device monitor -d firmware --filter send_on_enter`. Comandos: `scan`, `ssid <nome>`, `pass <senha>`, `status` (`maxGapUs` é o maior intervalo do loop desde o último `status`).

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
- Autorização: proposta Bearer token independente da senha AP (`COFFEE_WEB_TOKEN`, 32–128 caracteres, em `Secrets.h` ignorado pelo Git); API restrita à interface AP e Host IP literal; assets públicos também restritos ao AP; `PUT` exige Origin same-origin; sem CORS. A issue #23 não especifica o protocolo, então essa escolha precisa ser ratificada na revisão de S03.
- Entrada: `PUT` limitado a 256 bytes via callback raw do Arduino WebServer, requer Content-Length decimal e `application/json`, e usa parser estrito para duas strings (`ssid`, `password`), rejeitando JSON malformado, UTF-8 inválido, chave duplicada/desconhecida, tamanho excessivo e parâmetros fora do contrato. Respostas não ecoam credenciais. `CORE_DEBUG_LEVEL=0` desativa logs do core; o corpo de configuração não passa pelo parser genérico que o registra.
- Interface web permite informar token, consultar status, executar scan assíncrono e agendar conexão. Token fica em memória da página; senha STA é limpa do campo ao finalizar.
- `sh scripts/test-host.sh`: **aprovado** (`scaffold`, `WifiManager` e `WebServer`). Testes HTTP cobrem status autorizado, bearer ausente/incorreto, origem externa, acesso por STA, método/rota inválidos, scan `202`/`200`, escaping de SSID, configuração válida, JSON malformado/duplicado/tipo incorreto/UTF-8 inválido, Content-Length inválido, excesso de 256 bytes, Content-Type e rejeição de senha inválida.
- Não foi possível executar `pio run -d firmware` nem `pio run -d firmware -t buildfs`: PlatformIO não está instalado neste ambiente. A compilação do adaptador Arduino ESP32 (incluindo os callbacks `HTTPRaw`) e o empacotamento LittleFS ainda precisam ser confirmados com PlatformIO.
- Não houve ensaio físico. Medir `maxGapUs` com requests lentas/concorrentes e clientes que enviam corpo lentamente, confirmar o Host/IP de destino observado pelo ESP32 e validar `LittleFS` na placa. O servidor usado é o `WebServer` síncrono do core Arduino; seu parser pode esperar pela rede por até 5 s. Não declarar latência aprovada sem ensaio.
- `PUT /network/config` agenda a conexão, mas não persiste credenciais; `ConfigStore` permanece `NotImplemented` até a issue #10.
