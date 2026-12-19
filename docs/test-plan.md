# Plano de testes

## Disponível nesta base

`sh scripts/test-host.sh` compila em C++11 com `-Werror` e executa, sem ESP32: contratos (`scaffold_test`), Wi-Fi (`wifi_test`), API de rede (`web_test`), domínio (`domain_test`: JSON, NVS, receitas, sensores, atuadores, supervisor, controladores, interface local, pinagem), preparo com simulador de planta (`brew_test`) e API de receitas/preparo (`api_test`); depois os testes de UI (`test-web-ui.mjs`, `test-web-panel.mjs`) e a política de segredos/isolamento dos testes. Para sanitizadores: `EXTRA_CXXFLAGS="-fsanitize=address,undefined" sh scripts/test-host.sh`. `python3 scripts/test_analysis.py` testa as rotinas de caracterização térmica e calibração de vazão com dados sintéticos. `pio run -d firmware` e `pio run -d firmware -t buildfs` compilam/empacotam sem gravar. A matriz completa com rastreabilidade está em [acceptance-matrix.md](acceptance-matrix.md).

O simulador (`firmware/test/sim/PlantSimulator.h`) implementa `Sensors` e `Actuators`, registra comandos com timestamp, usa relógio manual (`ManualClock`) e permite injetar: sensor desconectado, amostra obsoleta, bomba travada, falta de água, falha de comando do aquecedor, sensor de vazão inválido e offset de temperatura. É determinístico (verificado comparando dois registros de comandos).

## Validação a construir pelos alunos

| Requisito | Casos mínimos / evidência |
|---|---|
| RF01 | boot limpo, AP protegido, scan, senha errada, timeout, reinicialização com NVS, queda de rede durante preparo, reset físico preserva receitas; HTTP: assets pelo AP, status/scan/config autorizados, Bearer ausente/incorreto, origem externa, método/rota inválidos, JSON malformado/duplicado/UTF-8 inválido, Content-Length ausente/inválido, Content-Type e corpo acima de 256 bytes; UI: scan sem redes, seleção de rede protegida/aberta, SSID manual, senha inválida, progresso, autenticação recusada, conexão concluída, teclado e viewport móvel |
| RF02 | CRUD/seleção, 1 e 5 etapas válidas, 0 e 6 rejeitadas, NaN/infinito, limites e strings, flash corrompida e escrita interrompida |
| RF03 | todas as transições, cinco etapas com pausa, cancelamento em cada estado ativo, início duplicado, relógio com overflow, rede ausente |
| RF04 | conferir estado, referência, temperatura, volume, vazão, etapa, progresso e falhas frente ao simulador e instrumentos |
| RF05 | ausência de água, sensor desconectado/obsoleto, sobretemperatura, travamento de fluxo, timeout, reset e falha de alimentação; saída desativada e reinício bloqueado |

Injetar relógio/amostras/falhas em testes de domínio sem ESP32. Depois integrar componentes simulados. Para hardware, registrar instrumentos, calibração, incerteza, condições, dados brutos e tolerâncias aprovadas antes de medir. Temperatura, volume, vazão e tempo de resposta de proteção ainda não têm tolerâncias definidas; não declarar aprovação sem valores acordados. Protocolos: `hardware/protocols/` (H04, S04, C01, C02) e `mechanical/cold-hydraulic-test.md`.

## Sequência de bancada

1. Revisar esquema, isolamento, fusíveis, corte térmico independente e análise de risco.
2. Testar saídas em cargas simuladas e baixa energia; confirmar estado de boot/reset.
3. Ensaiar hidráulica a frio, vazamentos e calibração de volume/vazão.
4. Liberar testes térmicos somente após validação das proteções independentes pela equipe responsável.
5. Integrar preparo, falhas e repetibilidade; guardar relatório associado às issues.

Cada PR informa comando, resultado e limitações. Ensaios físicos exigem evidência revisada; logs da simulação não substituem essas evidências.


## Interface de configuração Wi-Fi — issue #13

Teste automatizado local:

```sh
node --test scripts/test-web-ui.mjs
```

O teste usa DOM e `fetch` simulados e cobre: scan com resultados, seleção de rede protegida, envio de rede aberta manual, resposta HTTP de configuração inválida, erro de autenticação Wi-Fi durante polling, sucesso de conexão, ausência de persistência em `localStorage`/`sessionStorage` e ausência de logs no `console`. `sh scripts/test-host.sh` executa este teste junto dos contratos C++ e dos assets LittleFS.

Teste em bancada/dispositivo, ainda necessário:

1. Gravar firmware e filesystem com as credenciais de desenvolvimento; conectar um celular ao AP de configuração e abrir a UI pelo IP informado no README.
2. Com roteador desligado ou sem redes visíveis, executar scan, confirmar mensagem de lista vazia e informar SSID manualmente.
3. Repetir com uma rede protegida selecionada; inserir senha incorreta e confirmar mensagem de autenticação sem exibir a senha. Corrigir a senha e verificar a conclusão da conexão.
4. Testar uma rede aberta e confirmar que a senha fica desabilitada/vazia.
5. Navegar apenas com teclado (Tab, Shift+Tab, setas e Espaço), verificar ordem/foco/feedback com leitor de tela disponível e conferir os alvos de toque em viewport estreito (por exemplo, 360–390 CSS px) e orientação paisagem.
6. Recarregar a página e confirmar que token e senha não são restaurados pelo app; inspecionar armazenamento do navegador e logs seriais para garantir que credenciais não foram persistidas nem registradas.

O teste automatizado não substitui a validação com navegador móvel real, leitor de tela, AP/ESP32 nem inspeção dos logs do dispositivo.


## Autorização e segredos — issue #23 / S03

Teste automatizado de host (`sh scripts/test-host.sh`):

- Bearer correto, ausente, incorreto e token não configurado.
- Requisição sem Origin em GET, Origin externo, acesso pela STA em vez da interface AP e Host/origem não correspondentes.
- Para POST, PUT, PATCH e DELETE: Origin ausente ou externo é recusado; sem Bearer é recusado; Bearer + AP + Origin same-origin chega ao roteador (rota inexistente = `404`). `api_test` cobre as rotas RF02–RF04 com e sem autorização e confirma que o preflight não executa comandos.
- Tentativa de enviar token pela query string não autentica. Respostas de status/configuração/erro não ecoam token ou senha; JSON malformado, Content-Length inválido, mídia incorreta e corpo acima do limite são recusados.
- Checagem estática garante que o console serial não oferece comandos `ssid`/`pass`, não persiste configuração e não imprime nomes de redes; a camada de rede não contém chamadas de logging.

Ainda requer bancada: gerar credenciais únicas, acessar o AP com token válido/inválido, enviar origem indevida e JSON inválido por navegador/cliente HTTP, inspecionar logs seriais em nível de produção e confirmar que token/senha não aparecem em URL, resposta ou saída serial. Como HTTP não usa TLS, repetir avaliação em rede de gestão isolada; não usar credenciais reais em rede compartilhada.
