// Painel de preparo e monitoramento (RF03/RF04 / issue #32).
// A página nunca reinicia um preparo sozinha: só envia comandos por ação explícita.
(() => {
  'use strict';

  const byId = (id) => document.getElementById(id);
  const tokenInput = byId('api-token');
  const recipeSelect = byId('brew-recipe');
  const startButton = byId('brew-start');
  const cancelButton = byId('brew-cancel');
  const ackButton = byId('brew-ack');
  const monitorToggle = byId('brew-monitor');
  const heaterToggle = byId('brew-heater');
  const message = byId('brew-message');
  const progress = byId('brew-progress');
  const fields = {
    state: byId('brew-state'),
    fault: byId('brew-fault'),
    recipe: byId('brew-recipe-id'),
    stage: byId('brew-stage'),
    temperature: byId('brew-temperature'),
    target: byId('brew-target'),
    volume: byId('brew-volume'),
    flow: byId('brew-flow'),
    progressText: byId('brew-progress-text'),
    wait: byId('brew-wait'),
    outputs: byId('brew-outputs'),
    updated: byId('brew-updated')
  };

  const POLL_MS = 1000;
  let timer = null;
  let monitoring = false;
  let failures = 0;
  let lastStatus = null;

  const stateLabels = {
    idle: 'Em espera',
    pre_check: 'Verificações iniciais',
    heating: 'Aquecendo',
    dispensing: 'Despejando',
    waiting: 'Pausa programada',
    completed: 'Concluído',
    cancelled: 'Cancelado',
    error: 'Falha'
  };
  const faultLabels = {
    none: 'Nenhuma',
    no_water: 'Sem água no reservatório',
    sensor: 'Falha de sensor (leitura inválida ou obsoleta)',
    over_temperature: 'Sobretemperatura',
    timeout: 'Tempo limite excedido',
    actuator: 'Falha de acionamento',
    no_flow: 'Sem vazão (bomba ou circuito obstruído)',
    limits_not_configured: 'Limites/sintonia ainda não aprovados no firmware',
    not_implemented: 'Função não implementada'
  };
  const errorMessages = {
    missing_token: 'Informe o token de acesso.',
    unauthorized: 'Token de acesso incorreto ou ausente.',
    origin_forbidden: 'Abra esta página pelo ponto de acesso do equipamento.',
    brew_busy: 'Já existe um preparo em andamento ou aguardando reconhecimento.',
    fault_active: 'Há uma falha ativa. Resolva a causa antes de reconhecer ou iniciar.',
    nothing_to_acknowledge: 'Não há conclusão, cancelamento ou falha para reconhecer.',
    no_recipe_selected: 'Selecione uma receita.',
    recipe_not_found: 'Receita não encontrada. Atualize a lista de receitas.',
    invalid_recipe: 'A receita não atende aos limites atuais. Revise-a no editor.',
    limits_not_configured: 'Os limites ainda não foram aprovados e configurados no firmware; o preparo está bloqueado.',
    brew_unavailable: 'O controle de preparo não está disponível.',
    brew_active: 'Não é possível liberar o aquecimento durante um preparo. Cancele ou aguarde terminar.',
    network_unreachable: 'Sem comunicação com o equipamento. O preparo continua no equipamento; tentando novamente…'
  };

  function friendly(code) {
    return errorMessages[code] || 'O equipamento recusou a solicitação.';
  }

  async function api(path, options = {}) {
    const token = tokenInput.value;
    if (!token) throw new Error('missing_token');
    const headers = new Headers(options.headers || {});
    headers.set('Authorization', `Bearer ${token}`);
    if (options.body !== undefined) headers.set('Content-Type', 'application/json');
    let response;
    try {
      response = await fetch(path, { ...options, headers, cache: 'no-store', credentials: 'same-origin', referrerPolicy: 'no-referrer' });
    } catch (_) {
      throw new Error('network_unreachable');
    }
    let payload = {};
    try { payload = await response.json(); } catch (_) { /* sem JSON */ }
    if (!response.ok) {
      const code = payload && payload.error && payload.error.code;
      throw new Error(code || `http_${response.status}`);
    }
    return payload;
  }

  function fmt(value, unit, digits = 1) {
    if (value === null || value === undefined || !Number.isFinite(value)) return 'leitura indisponível';
    return `${value.toFixed(digits)} ${unit}`;
  }

  function setMessage(text, isError = false) {
    message.textContent = text;
    message.classList.toggle('error', isError);
  }

  const stateMessages = {
    completed: ['Preparo concluído. Reconheça para voltar ao estado de espera.', false],
    cancelled: ['Preparo cancelado. As saídas foram desligadas.', false],
    error: ['Preparo interrompido por falha. As saídas foram desligadas; resolva a causa e reconheça.', true]
  };

  function render(status) {
    const changed = !lastStatus || lastStatus.state !== status.state;
    lastStatus = status;
    if (changed && stateMessages[status.state]) setMessage(...stateMessages[status.state]);
    fields.state.textContent = stateLabels[status.state] || 'Estado desconhecido';
    fields.fault.textContent = faultLabels[status.fault] || status.fault || '—';
    fields.fault.classList.toggle('error', status.fault && status.fault !== 'none');
    fields.recipe.textContent = status.recipe_id || '—';
    fields.stage.textContent = status.stage_index === null || status.stage_index === undefined || !status.stage_count
      ? '—' : `${Math.min(status.stage_index + 1, status.stage_count)} de ${status.stage_count}`;
    fields.temperature.textContent = fmt(status.temperature_c, '°C');
    fields.temperature.classList.toggle('error', status.temperature_c === null);
    fields.target.textContent = status.target_temperature_c === null ? '—' : fmt(status.target_temperature_c, '°C');
    fields.volume.textContent = `${fmt(status.dispensed_ml, 'mL')} de ${fmt(status.total_volume_ml, 'mL')} (etapa: ${fmt(status.stage_volume_ml, 'mL')})` +
      (status.sensors && status.sensors.flow_estimated ? ' — estimado pela bomba' : '');
    const estimated = Boolean(status.sensors && status.sensors.flow_estimated);
    fields.flow.textContent = fmt(status.flow_ml_s, 'mL/s') + (estimated && status.flow_ml_s !== null ? ' (estimada)' : '');
    fields.flow.classList.toggle('error', status.flow_ml_s === null);
    const percent = Math.round(Math.max(0, Math.min(1, Number(status.progress) || 0)) * 100);
    progress.value = percent;
    fields.progressText.textContent = `${percent}%`;
    fields.wait.textContent = status.state === 'waiting' ? fmt(status.wait_remaining_s, 's', 0) : '—';
    const pct = (v) => `${Math.round(Math.max(0, Math.min(1, Number(v) || 0)) * 100)}%`;
    fields.outputs.textContent = `Resistência ${pct(status.heater_duty)} · Bomba ${pct(status.pump_duty)}`;
    if (typeof status.heater_permitted === 'boolean') heaterToggle.checked = status.heater_permitted;
    // Liberar só fora de preparo; bloquear é sempre permitido.
    heaterToggle.disabled = Boolean(status.active) && !status.heater_permitted;
    fields.updated.textContent = `Atualizado às ${new Date().toLocaleTimeString('pt-BR')}`;

    const active = Boolean(status.active);
    startButton.disabled = status.state !== 'idle';
    cancelButton.disabled = !active;
    ackButton.disabled = !['completed', 'cancelled', 'error'].includes(status.state);
    if (status.sensors && status.sensors.water_present === false) {
      setMessage('Reservatório sem água.', true);
    }
  }

  async function poll() {
    timer = null;
    try {
      render(await api('/api/v1/status'));
      if (failures) setMessage('Comunicação restabelecida.');
      failures = 0;
    } catch (error) {
      failures += 1;
      // A perda de conexão não interfere no preparo, que é executado no equipamento.
      setMessage(friendly(error.message), true);
    }
    if (monitoring) timer = window.setTimeout(poll, failures ? Math.min(POLL_MS * (failures + 1), 10000) : POLL_MS);
  }

  function setMonitoring(enabled) {
    monitoring = enabled;
    monitorToggle.textContent = enabled ? 'Pausar monitoramento' : 'Iniciar monitoramento';
    monitorToggle.setAttribute('aria-pressed', enabled ? 'true' : 'false');
    if (timer !== null) window.clearTimeout(timer);
    timer = null;
    return enabled ? poll() : Promise.resolve();
  }

  async function command(path, body, success) {
    [startButton, cancelButton, ackButton].forEach((b) => { b.disabled = true; });
    try {
      render(await api(path, { method: 'POST', body: JSON.stringify(body) }));
      setMessage(success);
    } catch (error) {
      setMessage(friendly(error.message), true);
      if (lastStatus) render(lastStatus);
      else startButton.disabled = false;
    }
  }

  startButton.addEventListener('click', () => {
    const id = recipeSelect && recipeSelect.value;
    if (!id) { setMessage(friendly('no_recipe_selected'), true); return undefined; }
    return command('/api/v1/brew/start', { recipe_id: id }, 'Preparo iniciado.');
  });
  cancelButton.addEventListener('click', () => command('/api/v1/brew/cancel', {}, 'Preparo cancelado. As saídas foram desligadas.'));
  ackButton.addEventListener('click', () => command('/api/v1/brew/acknowledge', {}, 'Reconhecido. O equipamento voltou ao estado de espera.'));
  monitorToggle.addEventListener('click', () => setMonitoring(!monitoring));
  heaterToggle.addEventListener('change', async () => {
    const wanted = Boolean(heaterToggle.checked);
    try {
      render(await api('/api/v1/brew/heater', { method: 'POST', body: JSON.stringify({ permitted: wanted }) }));
      setMessage(wanted ? 'Aquecimento liberado. Mantenha água no reservatório e supervisione.' :
        'Aquecimento bloqueado: o preparo roda a frio (só a bomba).', wanted);
    } catch (error) {
      heaterToggle.checked = !wanted;
      setMessage(friendly(error.message), true);
    }
  });

  cancelButton.disabled = true;
  ackButton.disabled = true;
  window.CoffeeBrew = { poll, setMonitoring };
})();
