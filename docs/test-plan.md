# Plano de testes

## Disponível nesta base

`sh scripts/test-host.sh` compila em C++11 e verifica os contratos da base inerte e o `WifiManager` com driver simulado. Os testes Wi-Fi cobrem senha AP, resultados/falhas/timeout de scan, rede ausente, falha de autenticação, timeout de conexão, queda e recuo de reconexão. Eles validam a máquina de estados, mas não substituem a compilação do driver ESP32 nem os ensaios físicos. `pio run -d firmware` compila ESP32; `pio run -d firmware -t buildfs` empacota os assets sem gravar placa. CI executa esses três comandos, a validação offline do backlog e `python3 scripts/test_publish_backlog.py` (quatro testes da publicação com API simulada, sem acesso ao GitHub).

## Validação a construir pelos alunos

| Requisito | Casos mínimos / evidência |
|---|---|
| RF01 | boot limpo, AP protegido, scan, senha errada, timeout, reinicialização com NVS, queda de rede durante preparo, reset físico preserva receitas; HTTP: assets pelo AP, status/scan/config autorizados, Bearer ausente/incorreto, origem externa, método/rota inválidos, JSON malformado/duplicado/UTF-8 inválido, Content-Length ausente/inválido, Content-Type e corpo acima de 256 bytes |
| RF02 | CRUD/seleção, 1 e 5 etapas válidas, 0 e 6 rejeitadas, NaN/infinito, limites e strings, flash corrompida e escrita interrompida |
| RF03 | todas as transições, cinco etapas com pausa, cancelamento em cada estado ativo, início duplicado, relógio com overflow, rede ausente |
| RF04 | conferir estado, referência, temperatura, volume, vazão, etapa, progresso e falhas frente ao simulador e instrumentos |
| RF05 | ausência de água, sensor desconectado/obsoleto, sobretemperatura, travamento de fluxo, timeout, reset e falha de alimentação; saída desativada e reinício bloqueado |

Injetar relógio/amostras/falhas em testes de domínio sem ESP32. Depois integrar componentes simulados. Para hardware, registrar instrumentos, calibração, incerteza, condições, dados brutos e tolerâncias aprovadas antes de medir. Temperatura, volume, vazão e tempo de resposta de proteção ainda não têm tolerâncias definidas; não declarar aprovação sem valores acordados.

## Sequência de bancada

1. Revisar esquema, isolamento, fusíveis, corte térmico independente e análise de risco.
2. Testar saídas em cargas simuladas e baixa energia; confirmar estado de boot/reset.
3. Ensaiar hidráulica a frio, vazamentos e calibração de volume/vazão.
4. Liberar testes térmicos somente após validação das proteções independentes pela equipe responsável.
5. Integrar preparo, falhas e repetibilidade; guardar relatório associado às issues.

Cada PR informa comando, resultado e limitações. Ensaios físicos exigem evidência revisada; logs da simulação não substituem essas evidências.
