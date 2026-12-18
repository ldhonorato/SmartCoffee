// Editor de receitas (RF02 / issue #18). Token apenas em memória (campo da página).
(() => {
  'use strict';

  const byId = (id) => document.getElementById(id);
  const tokenInput = byId('api-token');
  const refreshButton = byId('recipes-refresh');
  const listStatus = byId('recipes-status');
  const list = byId('recipe-list');
  const limitsHint = byId('recipe-limits');
  const form = byId('recipe-form');
  const formTitle = byId('recipe-form-title');
  const idInput = byId('recipe-id');
  const nameInput = byId('recipe-name');
  const temperatureInput = byId('recipe-temperature');
  const stagesContainer = byId('recipe-stages');
  const addStageButton = byId('recipe-add-stage');
  const newButton = byId('recipe-new');
  const saveButton = byId('recipe-save');
  const formStatus = byId('recipe-form-status');
  const formError = byId('recipe-error');
  const brewSelect = byId('brew-recipe');

  const MAX_STAGES = 5;
  let editingId = null;      // null = nova receita
  let stageRows = [];        // [{row, volume, flow, wait, remove}]
  let recipes = [];
  let selectedId = null;
  let pendingDelete = null;  // id aguardando confirmação explícita
  let invalidInput = null;

  const errorMessages = {
    missing_token: 'Informe o token de acesso para gerenciar receitas.',
    unauthorized: 'Token de acesso incorreto ou ausente.',
    origin_forbidden: 'Abra esta página pelo ponto de acesso do equipamento.',
    recipes_unavailable: 'O serviço de receitas não está disponível no equipamento.',
    limits_not_configured: 'Os limites de receita ainda não foram aprovados e configurados no firmware. Nenhuma receita pode ser salva.',
    recipe_conflict: 'Já existe uma receita com este identificador.',
    recipe_not_found: 'Receita não encontrada. Atualize a lista.',
    recipe_in_use: 'A receita está em preparo e não pode ser alterada ou excluída agora.',
    catalog_full: 'O catálogo atingiu o número máximo de receitas.',
    storage_failed: 'O equipamento não conseguiu gravar na memória. Tente novamente; a edição foi preservada.',
    invalid_json: 'Os dados do formulário não foram aceitos.',
    payload_too_large: 'A receita excede o tamanho aceito.',
    network_unreachable: 'Não foi possível comunicar com o equipamento. A edição foi preservada.'
  };

  const reasonMessages = {
    required: 'campo obrigatório',
    type: 'tipo inválido',
    length: 'texto longo demais',
    format: 'formato inválido',
    range: 'fora dos limites permitidos',
    count: 'use de 1 a 5 etapas',
    not_finite: 'informe um número válido',
    mismatch: 'não corresponde à receita editada',
    total_volume: 'volume total acima do permitido',
    unknown_field: 'campo não reconhecido'
  };

  const fieldLabels = {
    id: 'Identificador',
    name: 'Nome',
    temperature_c: 'Temperatura',
    stages: 'Etapas',
    volume_ml: 'volume',
    flow_ml_s: 'vazão',
    wait_s: 'espera'
  };

  function friendly(code) {
    return errorMessages[code] || 'O equipamento recusou a solicitação. A edição foi preservada.';
  }

  async function api(path, options = {}) {
    const token = tokenInput.value;
    if (!token) throw Object.assign(new Error('missing_token'), { payload: null });
    const headers = new Headers(options.headers || {});
    headers.set('Authorization', `Bearer ${token}`);
    if (options.body !== undefined) headers.set('Content-Type', 'application/json');
    let response;
    try {
      response = await fetch(path, { ...options, headers, cache: 'no-store', credentials: 'same-origin', referrerPolicy: 'no-referrer' });
    } catch (_) {
      throw Object.assign(new Error('network_unreachable'), { payload: null });
    }
    let payload = {};
    try { payload = await response.json(); } catch (_) { /* sem JSON */ }
    if (!response.ok) {
      const code = payload && payload.error && payload.error.code;
      throw Object.assign(new Error(code || `http_${response.status}`), { payload: payload && payload.error });
    }
    return payload;
  }

  function setText(element, text, isError = false) {
    element.textContent = text;
    element.classList.toggle('error', isError);
  }

  function setFormError(text) {
    formError.textContent = text;
    formError.hidden = !text;
  }

  function clearInvalid() {
    const inputs = [idInput, nameInput, temperatureInput];
    stageRows.forEach((r) => inputs.push(r.volume, r.flow, r.wait));
    inputs.forEach((input) => input.removeAttribute('aria-invalid'));
    invalidInput = null;
  }

  function inputForField(field) {
    if (field === 'id') return idInput;
    if (field === 'name') return nameInput;
    if (field === 'temperature_c') return temperatureInput;
    const match = /^stages\[(\d+)\]\.(volume_ml|flow_ml_s|wait_s)$/.exec(field || '');
    if (match) {
      const row = stageRows[Number(match[1])];
      if (!row) return null;
      return match[2] === 'volume_ml' ? row.volume : match[2] === 'flow_ml_s' ? row.flow : row.wait;
    }
    if (field === 'stages') return stageRows.length ? stageRows[0].volume : addStageButton;
    return null;
  }

  function describeField(field) {
    const match = /^stages\[(\d+)\]\.(\w+)$/.exec(field || '');
    if (match) return `Etapa ${Number(match[1]) + 1}, ${fieldLabels[match[2]] || match[2]}`;
    return fieldLabels[field] || 'Receita';
  }

  function markInvalid(field, reason) {
    clearInvalid();
    const input = inputForField(field);
    const message = `${describeField(field)}: ${reasonMessages[reason] || 'valor inválido'}.`;
    setFormError(message);
    if (input) {
      input.setAttribute('aria-invalid', 'true');
      input.focus();
      invalidInput = input;
    }
  }

  function renumberStages() {
    stageRows.forEach((r, index) => {
      r.legend.textContent = `Etapa ${index + 1}`;
      r.volume.id = `stage-${index}-volume`;
      r.flow.id = `stage-${index}-flow`;
      r.wait.id = `stage-${index}-wait`;
      r.volumeLabel.setAttribute('for', r.volume.id);
      r.flowLabel.setAttribute('for', r.flow.id);
      r.waitLabel.setAttribute('for', r.wait.id);
      r.remove.disabled = stageRows.length <= 1;
      r.remove.textContent = `Remover etapa ${index + 1}`;
    });
    addStageButton.disabled = stageRows.length >= MAX_STAGES;
  }

  function numberField(labelText, unit, step) {
    const label = document.createElement('label');
    label.textContent = `${labelText} (${unit})`;
    const input = document.createElement('input');
    input.type = 'number';
    input.inputMode = 'decimal';
    input.step = step;
    input.required = true;
    return { label, input };
  }

  function addStage(stage = { volume_ml: '', flow_ml_s: '', wait_s: 0 }) {
    if (stageRows.length >= MAX_STAGES) return;
    const row = document.createElement('fieldset');
    row.className = 'stage-row';
    const legend = document.createElement('legend');
    const volume = numberField('Volume', 'mL', 'any');
    const flow = numberField('Vazão', 'mL/s', 'any');
    const wait = numberField('Espera após o despejo', 's', 'any');
    volume.input.value = String(stage.volume_ml);
    flow.input.value = String(stage.flow_ml_s);
    wait.input.value = String(stage.wait_s);
    const remove = document.createElement('button');
    remove.type = 'button';
    remove.className = 'secondary';
    const entry = { row, legend, volume: volume.input, flow: flow.input, wait: wait.input, remove,
      volumeLabel: volume.label, flowLabel: flow.label, waitLabel: wait.label };
    remove.addEventListener('click', () => {
      if (stageRows.length <= 1) return;
      stageRows = stageRows.filter((r) => r !== entry);
      stagesContainer.replaceChildren(...stageRows.map((r) => r.row));
      renumberStages();
      addStageButton.focus();
    });
    row.append(legend, volume.label, volume.input, flow.label, flow.input, wait.label, wait.input, remove);
    stageRows.push(entry);
    stagesContainer.appendChild(row);
    renumberStages();
  }

  function fillForm(recipe) {
    editingId = recipe ? recipe.id : null;
    formTitle.textContent = recipe ? `Editar receita: ${recipe.name}` : 'Nova receita';
    idInput.value = recipe ? recipe.id : '';
    idInput.readOnly = Boolean(recipe);
    nameInput.value = recipe ? recipe.name : '';
    temperatureInput.value = recipe ? String(recipe.temperature_c) : '';
    stageRows = [];
    stagesContainer.replaceChildren();
    const stages = recipe && Array.isArray(recipe.stages) && recipe.stages.length ? recipe.stages : [undefined];
    stages.slice(0, MAX_STAGES).forEach((stage) => addStage(stage));
    clearInvalid();
    setFormError('');
    setText(formStatus, '');
  }

  function parseNumber(input) {
    const text = String(input.value).trim().replace(',', '.');
    if (text === '') return NaN;
    return Number(text);
  }

  // Validação local mínima; os limites oficiais são do firmware.
  function collect() {
    const recipe = {
      id: String(idInput.value).trim(),
      name: String(nameInput.value).trim(),
      temperature_c: parseNumber(temperatureInput),
      stages: stageRows.map((r) => ({ volume_ml: parseNumber(r.volume), flow_ml_s: parseNumber(r.flow), wait_s: parseNumber(r.wait) }))
    };
    if (!recipe.id) return { error: ['id', 'required'] };
    if (!/^[a-z0-9][a-z0-9_-]{0,31}$/.test(recipe.id)) return { error: ['id', 'format'] };
    if (!recipe.name) return { error: ['name', 'required'] };
    if (new TextEncoder().encode(recipe.name).length > 48) return { error: ['name', 'length'] };
    if (!Number.isFinite(recipe.temperature_c)) return { error: ['temperature_c', 'not_finite'] };
    if (recipe.stages.length < 1 || recipe.stages.length > MAX_STAGES) return { error: ['stages', 'count'] };
    for (let i = 0; i < recipe.stages.length; i += 1) {
      for (const key of ['volume_ml', 'flow_ml_s', 'wait_s']) {
        if (!Number.isFinite(recipe.stages[i][key])) return { error: [`stages[${i}].${key}`, 'not_finite'] };
      }
    }
    return { recipe };
  }

  function totalVolume(recipe) {
    return (recipe.stages || []).reduce((sum, s) => sum + (Number(s.volume_ml) || 0), 0);
  }

  function renderBrewOptions() {
    if (!brewSelect) return;
    const options = recipes.map((recipe) => {
      const option = document.createElement('option');
      option.value = recipe.id;
      option.textContent = recipe.name;
      option.selected = recipe.id === selectedId;
      return option;
    });
    brewSelect.replaceChildren(...options);
    if (selectedId) brewSelect.value = selectedId;
  }

  function renderList() {
    list.replaceChildren();
    if (!recipes.length) {
      const empty = document.createElement('li');
      empty.className = 'hint';
      empty.textContent = 'Nenhuma receita cadastrada.';
      list.appendChild(empty);
    }
    recipes.forEach((recipe) => {
      const item = document.createElement('li');
      item.className = 'recipe-item';
      const title = document.createElement('span');
      title.className = 'network-name';
      title.textContent = recipe.id === selectedId ? `${recipe.name} (selecionada)` : recipe.name;
      const meta = document.createElement('span');
      meta.className = 'network-meta';
      meta.textContent = `${recipe.stages.length} etapa(s) · ${totalVolume(recipe)} mL · ${recipe.temperature_c} °C`;

      const edit = document.createElement('button');
      edit.type = 'button';
      edit.className = 'secondary';
      edit.dataset.action = 'edit';
      edit.textContent = `Editar ${recipe.name}`;
      edit.addEventListener('click', () => { fillForm(recipe); nameInput.focus(); });

      const select = document.createElement('button');
      select.type = 'button';
      select.className = 'secondary';
      select.dataset.action = 'select';
      select.textContent = `Selecionar ${recipe.name}`;
      select.disabled = recipe.id === selectedId;
      select.addEventListener('click', () => selectRecipe(recipe.id));

      const remove = document.createElement('button');
      remove.type = 'button';
      remove.className = 'danger';
      remove.dataset.action = 'delete';
      const confirming = pendingDelete === recipe.id;
      remove.textContent = confirming ? `Confirmar exclusão de ${recipe.name}` : `Excluir ${recipe.name}`;
      remove.addEventListener('click', () => requestDelete(recipe.id));

      const actions = document.createElement('div');
      actions.className = 'actions';
      actions.append(edit, select, remove);
      if (confirming) {
        const keep = document.createElement('button');
        keep.type = 'button';
        keep.className = 'secondary';
        keep.dataset.action = 'keep';
        keep.textContent = 'Manter receita';
        keep.addEventListener('click', () => { pendingDelete = null; renderList(); });
        actions.appendChild(keep);
      }
      item.append(title, meta, actions);
      list.appendChild(item);
    });
    renderBrewOptions();
  }

  function describeLimits(limits) {
    if (!limits || !limits.configured) {
      return 'Limites ainda não configurados no firmware: o cadastro está bloqueado até a aprovação dos ensaios.';
    }
    return `Limites: temperatura ${limits.temperature_c.min}–${limits.temperature_c.max} °C; volume por etapa ${limits.volume_ml.min}–${limits.volume_ml.max} mL; vazão ${limits.flow_ml_s.min}–${limits.flow_ml_s.max} mL/s; espera até ${limits.wait_s.max} s; total até ${limits.total_volume_ml.max} mL; até ${limits.max_stages} etapas.`;
  }

  async function refresh() {
    refreshButton.disabled = true;
    setText(listStatus, 'Carregando receitas…');
    try {
      const limits = await api('/api/v1/limits');
      limitsHint.textContent = describeLimits(limits);
      const result = await api('/api/v1/recipes');
      recipes = Array.isArray(result.recipes) ? result.recipes : [];
      selectedId = typeof result.selected === 'string' ? result.selected : null;
      pendingDelete = null;
      renderList();
      let message = `${recipes.length} receita(s) carregada(s).`;
      if (result.storage === 'recovered') message += ' O catálogo foi recuperado de uma cópia de segurança.';
      if (result.storage === 'corrupt') message += ' Atenção: o armazenamento estava corrompido e foi reiniciado vazio.';
      setText(listStatus, message, result.storage === 'corrupt');
    } catch (error) {
      setText(listStatus, friendly(error.message), true);
    } finally {
      refreshButton.disabled = false;
    }
  }

  async function selectRecipe(id) {
    try {
      await api('/api/v1/selection', { method: 'PUT', body: JSON.stringify({ recipe_id: id }) });
      selectedId = id;
      renderList();
      setText(listStatus, 'Receita selecionada para o próximo preparo.');
    } catch (error) {
      setText(listStatus, friendly(error.message), true);
    }
  }

  async function requestDelete(id) {
    if (pendingDelete !== id) {
      // Primeira ação apenas pede confirmação explícita.
      pendingDelete = id;
      renderList();
      setText(listStatus, 'Confirme a exclusão. Esta ação não pode ser desfeita.');
      return;
    }
    pendingDelete = null;
    try {
      await api(`/api/v1/recipes/${encodeURIComponent(id)}`, { method: 'DELETE' });
      recipes = recipes.filter((r) => r.id !== id);
      if (selectedId === id) selectedId = null;
      if (editingId === id) fillForm(null);
      renderList();
      setText(listStatus, 'Receita excluída.');
    } catch (error) {
      renderList();
      setText(listStatus, friendly(error.message), true);
    }
  }

  async function save(event) {
    event.preventDefault();
    clearInvalid();
    setFormError('');
    const collected = collect();
    if (collected.error) {
      markInvalid(collected.error[0], collected.error[1]);
      return;
    }
    const recipe = collected.recipe;
    saveButton.disabled = true;
    setText(formStatus, 'Salvando…');
    try {
      const saved = editingId
        ? await api(`/api/v1/recipes/${encodeURIComponent(editingId)}`, { method: 'PUT', body: JSON.stringify(recipe) })
        : await api('/api/v1/recipes', { method: 'POST', body: JSON.stringify(recipe) });
      const index = recipes.findIndex((r) => r.id === saved.id);
      if (index >= 0) recipes[index] = saved; else recipes.push(saved);
      renderList();
      fillForm(saved);
      setText(formStatus, 'Receita salva.');
    } catch (error) {
      // A edição permanece no formulário em qualquer falha.
      setText(formStatus, '');
      if (error.payload && error.payload.field !== undefined && error.payload.reason) {
        markInvalid(error.payload.field, error.payload.reason);
      } else {
        setFormError(friendly(error.message));
      }
    } finally {
      saveButton.disabled = false;
    }
  }

  refreshButton.addEventListener('click', refresh);
  addStageButton.addEventListener('click', () => {
    addStage();
    const last = stageRows[stageRows.length - 1];
    if (last) last.volume.focus();
  });
  newButton.addEventListener('click', () => { fillForm(null); idInput.focus(); });
  form.addEventListener('submit', save);

  fillForm(null);
  // Exposto somente para testes automatizados (sem dados sensíveis).
  window.CoffeeRecipes = { refresh, get invalidInput() { return invalidInput; }, get stageCount() { return stageRows.length; } };
})();
