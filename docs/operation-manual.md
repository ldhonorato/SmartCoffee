# Manual de operação e entrega (T02 / issue #35)

**Estado: rascunho do manual + modelo do relatório final.** Seções marcadas ☐ dependem do protótipo físico.

## 1. Preparação do ambiente (reprodutível)
1. `python3 -m pip install platformio==6.2.0`; Node.js LTS.
2. `sh scripts/test-host.sh` e `python3 scripts/test_analysis.py` devem passar.
3. Copiar `Secrets.example.h` → `Secrets.h` com senha AP e token únicos.
4. Com hardware aprovado: preencher `BoardConfig.h` e `Calibration.h` (relatórios #24–#26) e compilar com `-DCOFFEE_ENABLE_ACTUATORS` em `build_flags`.
5. `pio run -d firmware -t upload` e `pio run -d firmware -t uploadfs`.

## 2. Primeiro uso
1. Encher o reservatório. Ligar o equipamento: LED piscando lento = modo de configuração.
2. Conectar ao Wi-Fi `CoffeeMaker-XXXX` (senha do aparelho) e abrir `http://192.168.4.1/`.
3. Informar o token, buscar redes e conectar. A rede só é gravada após conectar com sucesso.
4. Em **Receitas**, carregar a lista, criar uma receita (1 a 5 etapas) e selecioná-la.

## 3. Preparo
1. Em **Preparo**, escolher a receita, **Iniciar preparo** e **Iniciar monitoramento**.
2. Acompanhar estado, temperaturas, volume, vazão, etapa e progresso. Fechar a página ou perder o Wi-Fi não interrompe o preparo.
3. Para interromper: **Cancelar preparo** ou pressão curta no botão. Saídas desligam imediatamente.
4. Ao terminar (ou após cancelamento/falha): **Reconhecer** ou pressão curta.

## 4. Falhas
| Indicação | Significado | Ação |
|---|---|---|
| LED piscando rápido / estado "Falha" | falha retida | ver campo Falha; resolver a causa; reconhecer |
| Sem água | nível baixo | encher o reservatório e reconhecer |
| Falha de sensor | leitura inválida/obsoleta | desligar, verificar conexão do sensor |
| Sobretemperatura | acima do limite de firmware | desligar, aguardar esfriar; se o corte térmico atuou, rearmar somente após inspeção |
| Sem vazão / tempo limite | bomba ou circuito obstruído | desligar, inspecionar circuito |
| Limites não aprovados | parâmetros não configurados | concluir #24–#26 |

Reconhecer é recusado enquanto a causa persistir.

## 5. Reset de rede
Manter o botão pressionado por 5 s: a rede salva é apagada e o equipamento volta ao modo de configuração. Receitas são preservadas.

## 6. Limpeza e manutenção ☐
Preencher com base na mecânica (#8/#9): drenagem, descalcificação, inspeção do corte térmico.

## 7. Limitações conhecidas
HTTP sem TLS (usar AP isolado); token compilado no firmware; NVS não criptografada; servidor HTTP síncrono pode atrasar o laço com clientes lentos (medir em #33); nenhum ensaio físico registrado nesta versão.

---

# Modelo do relatório final

1. **Configuração ensaiada:** commit, `Calibration.h`, revisão PCB/CAD, fotos.
2. **Repetibilidade (☐):** N ≥ 5 preparos por receita de referência sob condições fixas. Para cada preparo: temperatura média e desvio na saída durante o despejo, volume total (balança), vazão média por etapa, duração por etapa e total. Apresentar média, desvio-padrão, mín./máx. e comparação com as tolerâncias aprovadas (D12).
3. **Desvios e falhas observadas**, com causa e correção.
4. **Matriz de aceitação** ([acceptance-matrix.md](acceptance-matrix.md)) com as duas colunas preenchidas.
5. **Manual de montagem**: passo a passo com fotos, torque/fixações, cabos.
6. **Pendências e limitações.**
7. **Reprodução por equipe distinta:** quem, quando, resultado, divergências.
