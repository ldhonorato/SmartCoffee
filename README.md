# ☕ SmartCoffee — Cafeteira Automática de Café Coado

Cafeteira automática baseada em **ESP32** que aquece a água, controla a vazão da bomba e executa **receitas de café coado em etapas** (volume, vazão e tempo de espera), tudo configurado e acompanhado pelo **celular, por uma interface web** servida pela própria placa.

Projeto da disciplina **Sistemas Embarcados** — Engenharia de Controle e Automação, **IFPB Campus Cajazeiras** (turma 2026.2), sob orientação do Prof. Leandro Honorato de S. Silva.

> **Estado (21/12/2026):** firmware completo gravado e funcionando na ESP32 da bancada (Wi-Fi, interface web, DS18B20, bomba com PWM, relé do aquecimento, botão e OTA). Os testes com aquecimento real são feitos **somente sob supervisão**, porque o protótipo ainda não tem corte térmico independente nem sensor de nível de água (ver [Segurança](#-segurança)).

---

## Sumário

1. [Como funciona](#-como-funciona)
2. [Funcionalidades](#-funcionalidades)
3. [Hardware e pinagem](#-hardware-e-pinagem)
4. [Arquitetura do firmware](#-arquitetura-do-firmware)
5. [Como compilar e gravar](#-como-compilar-e-gravar-na-esp32)
6. [Como usar](#-como-usar-a-cafeteira)
7. [Receitas de exemplo](#-receitas-de-exemplo)
8. [API REST](#-api-rest)
9. [Segurança](#-segurança)
10. [Testes e simulador](#-testes-e-simulador-sem-hardware)
11. [Estrutura do repositório](#-estrutura-do-repositório)
12. [Equipe](#-equipe)
13. [Documentação](#-documentação)

---

## 🔎 Como funciona

![Diagrama de contexto](docs/img/diagrama-contexto.png)

1. O usuário conecta o celular à rede da cafeteira (ou à rede local) e abre a interface web.
2. Cria ou escolhe uma **receita**: temperatura da água e até **5 etapas** de despejo.
3. Libera o aquecimento e inicia o preparo. A ESP32:
   - aquece a água da chaleira até a temperatura alvo (controle **PI**);
   - aciona a bomba com a **potência (PWM) que gera a vazão pedida**, despejando cada etapa sobre o filtro V60;
   - espera o tempo programado entre as etapas (*bloom*, por exemplo);
   - supervisiona tudo o tempo todo e **desliga bomba e aquecedor** ao menor sinal de falha.
4. O painel mostra em tempo real: estado, temperatura, volume despejado, vazão, etapa e progresso.

Depois de iniciado, o preparo **não depende do Wi-Fi**: se o celular desconectar, a receita continua.

---

## ✨ Funcionalidades

| Requisito | O que faz |
|---|---|
| **Wi-Fi (RF01)** | Em condição de fábrica a ESP32 cria a rede `CoffeeMaker-XXXX` (WPA2). Pela página é possível escanear redes, escolher uma e conectar. A configuração fica salva na NVS. Segurar o botão por **5 s** restaura a configuração de rede. |
| **Receitas (RF02)** | Criar, editar, excluir e selecionar até **16 receitas** com 1 a 5 etapas. Tudo é validado no firmware (limites por campo) e salvo no LittleFS com escrita atômica. |
| **Preparo (RF03)** | Máquina de estados explícita: `idle → pre_check → heating → dispensing ⇄ waiting → completed / cancelled / error`. |
| **Monitoramento (RF04)** | Painel atualizado a cada 1 s: temperatura medida e alvo, volume, vazão (estimada), etapa, progresso, potência da bomba e do aquecedor e falha ativa. |
| **Segurança (RF05)** | Corte por sobretemperatura (97 °C), falha de sensor, aquecimento sem efeito, timeouts, saídas desligadas no boot e permissão explícita de aquecimento. |
| **OTA** | Atualização do firmware pela rede (biblioteca `AtualizadorOTA`, porta 3232, com senha). |

---

## 🔧 Hardware e pinagem

![Diagrama de blocos](docs/img/diagrama-blocos.png)

| Função | Componente | Pino ESP32 | Observação |
|---|---|---|---|
| Temperatura da água | DS18B20 à prova d’água (imerso no reservatório) | **GPIO4** (D4) | OneWire, pull-up de 4,7 kΩ para 3,3 V |
| Bomba | Bomba 220 V + módulo de atenuação AC 8 A | **GPIO14** (D14) | PWM 1 kHz, 10 bits; potência mínima útil **40 %** |
| Aquecimento | Chaleira elétrica 1,8 L + módulo relé 10 A | **GPIO25** (D25) | Saída proporcional no tempo; movido do GPIO12 (pino de *strapping*) |
| Botão | Botão de pressão para o GND | **GPIO27** (D27) | Toque curto: cancelar / reconhecer falha. **5 s**: reset de rede |
| Alimentação | Fonte chaveada 5 V / 6 A | VIN / GND | GND comum entre ESP32 e módulos |

A pinagem está em [`BoardConfig.h`](firmware/include/coffee/config/BoardConfig.h). Detalhes elétricos estão em [hardware/interfaces.md](hardware/interfaces.md). A lista de materiais com custos está na [Entrega 1](docs/entregas/Entrega_1_Cafeteira_Automatica.pdf).

### Calibração da bomba (medida em bancada)

| PWM | Tempo para 300 mL | Vazão |
|---|---|---|
| 50 % | 44,47 s | 6,75 mL/s |
| 80 % | 40,30 s | 7,44 mL/s |

Com esses dois pontos foi obtido o modelo linear usado pelo firmware:

```
vazão (mL/s) = 5,581 + 2,330 × duty        (duty de 0,40 a 1,00)
```

Por isso as receitas aceitam vazões de **6,6 a 7,9 mL/s**. Como não há sensor de vazão, **o volume é estimado** integrando esse modelo no tempo. A medição real (célula de carga + HX711 sob a jarra) está prevista para a próxima etapa.

---

## 🧠 Arquitetura do firmware

Firmware em **C++11 / Arduino (PlatformIO)**, organizado em módulos independentes, com **laço cooperativo sem esperas bloqueantes** e **injeção de dependências pelo construtor**. Assim a lógica roda e é testada no computador, sem a placa.

```mermaid
stateDiagram-v2
    [*] --> idle
    idle --> pre_check: iniciar
    pre_check --> heating: sensores OK
    pre_check --> dispensing: modo frio (aquecimento não liberado)
    heating --> dispensing: temperatura dentro de ±2 °C
    dispensing --> waiting: volume da etapa atingido
    waiting --> dispensing: próxima etapa
    waiting --> completed: última etapa
    dispensing --> completed: última etapa sem espera
    pre_check --> error
    heating --> error
    dispensing --> error
    waiting --> error
    heating --> cancelled: cancelar
    dispensing --> cancelled: cancelar
    waiting --> cancelled: cancelar
    error --> idle: reconhecer
    completed --> idle
    cancelled --> idle
```

| Camada | Pasta | Responsabilidade |
|---|---|---|
| Configuração | `include/coffee/config` | Pinagem (`BoardConfig.h`), limites e sintonia (`Calibration.h`), segredos (`Secrets.h`) |
| Modelos | `models` | Tipos de receita, estado, falhas e leituras |
| Drivers | `drivers` | GPIO, PWM (LEDC), DS18B20 não bloqueante, atuadores com desligamento seguro |
| Controle | `control` | `TemperatureController` (PI com anti-windup), `FlowController` (feedforward do modelo da bomba), `SafetyController` |
| Núcleo | `core` | `BrewController`: máquina de estados do preparo |
| Serviços | `services` | `RecipeManager` (LittleFS), `ConfigStore` (NVS com CRC), `RecipeCodec` (JSON estrito) |
| Rede | `network` | `WifiManager` (AP/STA), `WebServer` (páginas + API REST com token) |
| Interface local | `ui` | Botão: toque curto e pressionamento longo |
| Web | `firmware/data` | `index.html`, `app.js` (Wi-Fi), `recipes.js` (receitas), `brew.js` (preparo), `style.css` |

As decisões de projeto estão registradas em [docs/decisions.md](docs/decisions.md) e a arquitetura detalhada em [docs/architecture.md](docs/architecture.md).

---

## 🚀 Como compilar e gravar na ESP32

### 1. Pré-requisitos

- [VS Code](https://code.visualstudio.com/) com a extensão **PlatformIO IDE**.
- ESP32 DevKit V1 (30 pinos) e cabo USB **de dados**.
- Na primeira compilação o PlatformIO baixa o toolchain e as bibliotecas (`AtualizadorOTA`, `OneWire`, `DallasTemperature`).

### 2. Clonar e abrir

```sh
git clone https://github.com/lucas8022/SmartCoffee.git
cd SmartCoffee
```

No VS Code, abra a pasta **`firmware/`** como projeto PlatformIO.

### 3. Criar os arquivos locais (não vão para o Git)

```sh
cd firmware/include/coffee/config
cp Secrets.example.h Secrets.h
cp Calibration.bancada.example.h Calibration.h
```

- **`Secrets.h`**: defina a senha do AP (`COFFEE_AP_PASSWORD`, mín. 8 caracteres), um token aleatório para a API (`COFFEE_WEB_TOKEN`, mín. 32 caracteres) e a senha de OTA (`COFFEE_OTA_PASSWORD`). Opcionalmente informe `COFFEE_STA_SSID`/`COFFEE_STA_PASSWORD` para a placa já entrar na rede local no primeiro boot, e `COFFEE_WEB_ALLOW_STA` para liberar a interface também pela rede local (uso de bancada).
- **`Calibration.h`**: limites das receitas, segurança, sintonia do PI e modelo da bomba. O arquivo `Calibration.bancada.example.h` traz os valores **preliminares** do protótipo. Sem esse arquivo o firmware compila, mas **bloqueia o preparo** (`limits_not_configured`).

> 🔒 `Secrets.h`, `Calibration.h` e `ota.ini` estão no `.gitignore`. **Nunca** os envie ao repositório.

### 4. Habilitar os atuadores reais

Por segurança, o firmware **não aciona bomba nem aquecedor** se não for compilado com a flag abaixo. Em `firmware/platformio.ini`:

```ini
build_flags = -Isrc -DCORE_DEBUG_LEVEL=0 -DCOFFEE_ENABLE_ACTUATORS
```

### 5. Gravar

Na barra do PlatformIO (ou no terminal, dentro de `firmware/`):

```sh
pio run -t upload        # grava o firmware
pio run -t uploadfs      # grava a interface web (pasta data/) no LittleFS
pio device monitor       # log serial a 115200
```

No log deve aparecer algo como:

```
DS18B20 encontrados: 1
OTA ativo: coffeemaker-b417
Wi-Fi conectado. IP: 192.168.x.x
```

### 6. (Opcional) Gravar pela rede — OTA

```sh
cp ota.example.ini ota.ini   # informe o IP da placa e a senha de OTA
pio run -e ota -t upload
```

Se aparecer `No response from device`, libere o Python/espota no Firewall do Windows (a placa precisa conseguir se conectar de volta ao computador).

---

## 📱 Como usar a cafeteira

1. **Conectar**: no celular, entre na rede `CoffeeMaker-XXXX` com a senha do AP e abra **http://192.168.4.1/**. Se a placa estiver na rede local com `COFFEE_WEB_ALLOW_STA`, use o IP mostrado no log serial.
2. **Token**: cole o `COFFEE_WEB_TOKEN` no campo da página. Ele fica só na memória do navegador.
3. **Wi-Fi** (opcional): em *Wi-Fi*, escaneie, escolha a rede e conecte.
4. **Receitas**: em *Receitas*, crie a receita (nome, temperatura e etapas). Valores fora dos limites são recusados com a indicação do campo errado.
5. **Preparo**: em *Preparo*, selecione a receita e:
   - marque **“Liberar aquecimento”** para aquecer a água (sem a marcação o preparo roda em **modo frio**, útil para testar a bomba);
   - clique em **Iniciar** e acompanhe o painel;
   - **Cancelar** para tudo imediatamente.
6. **Falhas**: o painel mostra a causa (`over_temperature`, `sensor`, `timeout`, …). Corrija e clique em **Reconhecer** (ou dê um toque curto no botão).

**Botão físico (GPIO27):**

| Ação | Efeito |
|---|---|
| Toque curto | Cancela o preparo / reconhece a falha |
| Segurar **5 s** | Apaga a rede salva e volta ao modo AP de fábrica |

---

## ☕ Receitas de exemplo

Compatíveis com os limites da bancada (vazão de 6,6 a 7,9 mL/s, até 300 mL por etapa, espera de até 120 s):

| Receita | Temp. | Etapa 1 | Etapa 2 | Etapa 3 | Etapa 4 |
|---|---|---|---|---|---|
| V60 clássico (15 g / 250 mL) | 93 °C | 40 mL · 7,0 mL/s · 35 s | 110 mL · 7,5 mL/s · 20 s | 100 mL · 7,0 mL/s · 0 s | — |
| Suave (18 g / 300 mL) | 90 °C | 50 mL · 6,8 mL/s · 40 s | 125 mL · 7,2 mL/s · 25 s | 125 mL · 7,2 mL/s · 0 s | — |
| Quatro pulsos (20 g / 320 mL) | 92 °C | 60 mL · 7,0 mL/s · 40 s | 90 mL · 7,5 mL/s · 15 s | 90 mL · 7,5 mL/s · 15 s | 80 mL · 7,0 mL/s · 0 s |

Formato JSON aceito pela API:

```json
{
  "id": "v60-classico",
  "name": "V60 clássico",
  "temperature_c": 93,
  "stage_count": 3,
  "stages": [
    { "volume_ml": 40,  "flow_ml_s": 7.0, "wait_s": 35 },
    { "volume_ml": 110, "flow_ml_s": 7.5, "wait_s": 20 },
    { "volume_ml": 100, "flow_ml_s": 7.0, "wait_s": 0 }
  ]
}
```

---

## 🌐 API REST

Todas as rotas exigem `Authorization: Bearer <COFFEE_WEB_TOKEN>`. As requisições de escrita também exigem `Origin` da própria página. A documentação completa (códigos de erro e corpos) está em [docs/interfaces.md](docs/interfaces.md).

| Método e rota | Descrição |
|---|---|
| `GET /api/v1/status` | Estado do preparo, temperatura, volume, vazão, falha, potências, tempo de laço |
| `GET /api/v1/limits` | Limites aceitos para receitas |
| `GET / POST /api/v1/recipes` | Lista / cria receita |
| `GET / PUT / DELETE /api/v1/recipes/{id}` | Consulta / substitui / exclui receita |
| `GET / PUT /api/v1/selection` | Receita selecionada |
| `POST /api/v1/brew/start` | Inicia o preparo (`{"recipe_id": "..."}` ou a seleção atual) |
| `POST /api/v1/brew/cancel` | Cancela (idempotente) |
| `POST /api/v1/brew/acknowledge` | Reconhece a falha |
| `POST /api/v1/brew/heater` | `{"permitted": true/false}`: libera ou bloqueia o aquecimento |
| `GET /api/v1/network/status` · `GET /api/v1/network/scan` · `PUT /api/v1/network/config` | Wi-Fi |

Exemplo:

```sh
curl -H "Authorization: Bearer $TOKEN" http://192.168.4.1/api/v1/status
```

---

## 🛡️ Segurança

| Proteção | Como funciona |
|---|---|
| Sobretemperatura | Acima de **97 °C** desliga tudo e trava em erro até ser reconhecida |
| Sensor | DS18B20 ausente (‑127 °C), leitura implausível ou parada por **3 s** → falha `sensor` |
| Aquecimento sem efeito | Com a resistência ligada, a temperatura tem de subir **≥ 1 °C a cada 2 min** (detecta chaleira vazia ou sensor fora da água) |
| Timeouts | Aquecimento ≤ **15 min** por fase; cada despejo ≤ 2 × (volume ÷ vazão) + 5 s; bomba sem progresso por 3 s → falha |
| Boot seguro | Saídas iniciam desligadas, aquecimento **bloqueado a cada boot** e preparo nunca retoma sozinho |
| Permissão explícita | O aquecedor só liga com “Liberar aquecimento” marcado no app |
| Acesso | AP WPA2, token Bearer, verificação de `Origin`; segredos fora do Git |

> ⚠️ **Limitações conhecidas do protótipo**
> - **Não há corte térmico independente do firmware** nem **sensor de nível de água**. Aqueça **sempre com alguém supervisionando**. Está proposto um termostato bimetálico KSD301 (95 °C, NF) em série com a resistência.
> - O módulo de atenuação AC recebe PWM sem sincronismo com a rede. A estabilidade da vazão ainda está em validação.
> - Partes em **220 V** precisam de isolamento, aterramento e separação física da baixa tensão e da água.

---

## 🧪 Testes e simulador (sem hardware)

Toda a lógica (receitas, máquina de estados, controle, segurança, API e interface) é testada **no computador**:

```sh
sh scripts/test-host.sh          # testes C++ (g++ -Werror) + testes da interface (Node)
python3 scripts/test_analysis.py # scripts de análise de ensaios
```

Também dá para **usar a cafeteira sem a placa**, com uma planta térmica e hidráulica simulada (tempo 10× mais rápido):

```sh
sh scripts/run-simulator.sh
# abre a interface em http://127.0.0.1:8080/ (token impresso no terminal)
# injetar falhas: /sim/fault?name=no_water|sensor|stuck_pump|clear
```

Ferramentas de bancada:
- `scripts/calibrate-flow.py`: calcula o modelo de vazão a partir de medições.
- `scripts/analyze-thermal.py`: analisa o ensaio térmico e sugere a sintonia do PI.

O CI (`.github/workflows/firmware.yml`) roda os testes a cada push.

---

## 📁 Estrutura do repositório

```text
SmartCoffee/
├── firmware/                    # projeto PlatformIO (abrir esta pasta no VS Code)
│   ├── platformio.ini
│   ├── ota.example.ini          # modelo para gravação OTA
│   ├── include/coffee/
│   │   ├── config/              # BoardConfig.h, AppConfig.h, *.example.h
│   │   ├── models/ drivers/ control/ core/ services/ network/ ui/ util/
│   ├── src/                     # implementação + main.cpp
│   ├── data/                    # interface web (LittleFS)
│   ├── test/                    # testes de host e simulador de planta
│   └── tools/host_simulator.cpp
├── docs/
│   ├── entregas/                # Entrega 1 (requisitos, arquitetura, BOM, equipe, cronograma)
│   ├── img/                     # diagramas (PNG + fonte Graphviz .dot)
│   └── *.md                     # requisitos, arquitetura, interfaces, decisões, testes…
├── hardware/                    # pinagem, riscos, checklist e protocolos de ensaio
├── mechanical/                  # envelope mecânico e teste hidráulico a frio
└── scripts/                     # testes, simulador e análise de ensaios
```

---

## 👥 Equipe

| Integrante | Núcleo |
|---|---|
| Lucas Felix Soares | Interface |
| Yuri Rodrigues Paulino | Interface |
| José Carlos Meira da Nobrega Junior | Interface |
| Mateus Alves Leite | Firmware e mecânica (montagem, CAD) |
| Ramon Alves Patricio de Souza | Firmware e mecânica (montagem, CAD) |
| Antonio Kaique Lima de Sousa | Firmware e mecânica (montagem, CAD) |
| Milton Neto Lobo Brilhante | Firmware e mecânica (montagem, CAD) |

Repositório original da disciplina: [ldhonorato/SmartCoffee](https://github.com/ldhonorato/SmartCoffee).

---

## 📚 Documentação

- **Entrega 1** — [PDF](docs/entregas/Entrega_1_Cafeteira_Automatica.pdf) · [DOCX](docs/entregas/Entrega_1_Cafeteira_Automatica.docx)
- [Requisitos](docs/requirements.md) · [Arquitetura](docs/architecture.md) · [Interfaces e API](docs/interfaces.md) · [Decisões](docs/decisions.md)
- [Plano de testes](docs/test-plan.md) · [Matriz de aceitação](docs/acceptance-matrix.md) · [Integração](docs/integration.md) · [Manual de operação](docs/operation-manual.md)
- [Hardware](hardware/README.md) · [Mecânica](mechanical/README.md) · [Protocolos de ensaio](hardware/protocols/)
- [Como contribuir](CONTRIBUTING.md) · [Backlog](docs/backlog.md) · [Proposta original](docs/proposal-original.md)
