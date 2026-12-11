# Requisitos

Status: objetivos a implementar, não funcionalidades disponíveis.



### RF01 — Configuração da rede Wi-Fi

Em condições de fábrica, a ESP32 deverá operar como Access Point, disponibilizando uma rede Wi-Fi protegida e uma interface web para configuração.

O usuário deverá conseguir:

- visualizar redes Wi-Fi disponíveis;
- selecionar ou informar uma rede;
- informar suas credenciais;
- salvar a configuração;
- conectar a cafeteira à rede selecionada.

As configurações deverão persistir após desligamento e reinicialização.

Deverá existir um mecanismo físico para restaurar as configurações de rede e retornar ao modo de configuração. Falhas de conexão deverão ser tratadas sem bloquear o restante do firmware.

### RF02 — Gerenciamento de receitas

O sistema deverá permitir criar, editar, consultar, excluir, selecionar e armazenar receitas de café.

Cada receita deverá conter:

- identificador;
- nome;
- temperatura de referência da água;
- quantidade de etapas;
- sequência de etapas de despejo.

Cada etapa deverá possuir:

- volume de água em mL;
- vazão desejada em mL/s;
- tempo de espera após o despejo em segundos.

Inicialmente, considerar até cinco etapas por receita. Os limites dos parâmetros deverão ser configuráveis e validados pelo firmware.

### RF03 — Execução de receitas

O sistema deverá executar automaticamente a receita selecionada, utilizando uma máquina de estados explícita.

A execução deverá contemplar:

- verificações iniciais;
- aquecimento;
- controle de temperatura;
- execução das etapas de despejo;
- controle de volume e vazão;
- pausas programadas;
- finalização;
- cancelamento;
- tratamento de falhas.

A execução não deverá depender da disponibilidade da conexão Wi-Fi após o início do preparo.

### RF04 — Monitoramento

O sistema deverá disponibilizar informações sobre:

- estado atual;
- temperatura medida;
- temperatura de referência;
- volume dispensado;
- vazão;
- etapa atual da receita;
- progresso do preparo;
- falhas detectadas.

### RF05 — Segurança

O sistema deverá possuir mecanismos de proteção contra condições anormais, incluindo ausência de água, falhas de sensores, sobretemperatura, timeout e acionamento indevido de atuadores.

O aquecedor e a bomba deverão iniciar desativados e permanecer em condição segura em caso de falha ou reinicialização.

A segurança não deverá depender exclusivamente do firmware. As proteções elétricas e térmicas independentes deverão ser definidas e validadas pela equipe de hardware antes de testes com aquecimento real.


## Restrições transversais

Até cinco etapas; parâmetros validados no firmware; nenhum segredo versionado; controle sem esperas bloqueantes; FreeRTOS somente mediante justificativa. Limites e tolerâncias devem ser aprovados após caracterização. Simulação não habilita hardware.

Rastreabilidade de requisitos, entregas e dependências: [backlog](backlog.md).
