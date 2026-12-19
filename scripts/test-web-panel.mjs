// Testes do editor de receitas (#18) e do painel de preparo (#32) com DOM/fetch simulados.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import vm from 'node:vm';
import test from 'node:test';

class FakeClassList {
  constructor() { this.values = new Set(); }
  add(v) { this.values.add(v); }
  remove(v) { this.values.delete(v); }
  contains(v) { return this.values.has(v); }
  toggle(v, force) {
    const add = force === undefined ? !this.values.has(v) : Boolean(force);
    if (add) this.values.add(v); else this.values.delete(v);
    return add;
  }
}

class FakeElement {
  constructor(tagName = 'div', id = '') {
    this.tagName = tagName.toUpperCase();
    this.id = id;
    this.children = [];
    this.listeners = new Map();
    this.classList = new FakeClassList();
    this.attributes = {};
    this.dataset = {};
    this.textContent = '';
    this.value = '';
    this.hidden = false;
    this.disabled = false;
    this.readOnly = false;
    this.focused = false;
  }
  addEventListener(type, cb) {
    const list = this.listeners.get(type) || [];
    list.push(cb);
    this.listeners.set(type, list);
  }
  async dispatch(type) {
    const event = { preventDefault() { this.defaultPrevented = true; } };
    for (const cb of this.listeners.get(type) || []) await cb(event);
    return event;
  }
  appendChild(c) { this.children.push(c); return c; }
  append(...c) { this.children.push(...c); }
  replaceChildren(...c) { this.children = [...c]; }
  setAttribute(k, v) { this.attributes[k] = String(v); }
  getAttribute(k) { return Object.prototype.hasOwnProperty.call(this.attributes, k) ? this.attributes[k] : null; }
  removeAttribute(k) { delete this.attributes[k]; }
  focus() { this.focused = true; }
}

function walk(root, predicate, out = []) {
  for (const child of root.children) {
    if (predicate(child)) out.push(child);
    walk(child, predicate, out);
  }
  return out;
}

const ids = [
  'api-token', 'recipes-refresh', 'recipes-status', 'recipe-list', 'recipe-limits', 'recipe-form', 'recipe-form-title',
  'recipe-id', 'recipe-name', 'recipe-temperature', 'recipe-stages', 'recipe-add-stage', 'recipe-new', 'recipe-save',
  'recipe-form-status', 'recipe-error', 'brew-recipe', 'brew-start', 'brew-cancel', 'brew-ack', 'brew-monitor',
  'brew-message', 'brew-progress', 'brew-state', 'brew-fault', 'brew-recipe-id', 'brew-stage', 'brew-temperature',
  'brew-target', 'brew-volume', 'brew-flow', 'brew-progress-text', 'brew-wait', 'brew-updated',
  'brew-heater', 'brew-outputs'
];

function response(status, payload) {
  return { ok: status >= 200 && status < 300, status, async json() { return payload; } };
}

const limits = {
  configured: true, max_stages: 5, max_recipes: 16, max_id_bytes: 32, max_name_bytes: 48,
  temperature_c: { min: 40, max: 96 }, volume_ml: { min: 5, max: 300 }, flow_ml_s: { min: 1, max: 10 },
  wait_s: { min: 0, max: 120 }, total_volume_ml: { max: 600 }
};
const v60 = { id: 'v60', name: 'V60', temperature_c: 93, stage_count: 1, stages: [{ volume_ml: 50, flow_ml_s: 5, wait_s: 30 }] };

async function harness(responses, scripts) {
  const elements = new Map(ids.map((id) => [id, new FakeElement(id === 'recipe-form' ? 'form' : 'div', id)]));
  elements.get('api-token').value = 't'.repeat(40);
  const calls = [];
  const timers = new Map();
  let timerId = 0;
  const storage = { setItem() { throw new Error('storage must not be used'); }, getItem() { throw new Error('storage must not be used'); } };
  const context = {
    document: { getElementById: (id) => elements.get(id) || null, createElement: (t) => new FakeElement(t) },
    window: {
      setTimeout(cb) { timerId += 1; timers.set(timerId, cb); return timerId; },
      clearTimeout(id) { timers.delete(id); }
    },
    localStorage: storage,
    sessionStorage: storage,
    console: { log() { throw new Error('console must not be used'); }, error() { throw new Error('console must not be used'); } },
    Headers, TextEncoder, encodeURIComponent, Date,
    fetch: async (path, options) => {
      calls.push({ path, options });
      const next = responses.shift();
      if (!next) throw new Error(`Unexpected fetch ${path}`);
      if (next === 'offline') throw new TypeError('Failed to fetch');
      return next;
    }
  };
  context.window.document = context.document;
  for (const script of scripts) {
    const source = await readFile(new URL(`../firmware/data/${script}`, import.meta.url), 'utf8');
    vm.runInNewContext(source, context, { filename: script });
  }
  return {
    elements, calls, timers, context,
    buttons(action) { return walk(elements.get('recipe-list'), (e) => e.dataset && e.dataset.action === action); },
    stageInputs() { return walk(elements.get('recipe-stages'), (e) => e.tagName === 'INPUT'); },
    stageButtons() { return walk(elements.get('recipe-stages'), (e) => e.tagName === 'BUTTON'); },
    async runTimer() {
      const next = timers.entries().next();
      assert.equal(next.done, false, 'expected timer');
      timers.delete(next.value[0]);
      await next.value[1]();
    }
  };
}

test('loads recipes, limits and fills the brew selector', async () => {
  const h = await harness([response(200, limits), response(200, { selected: 'v60', storage: 'ok', recipes: [v60] })], ['recipes.js']);
  await h.elements.get('recipes-refresh').dispatch('click');
  assert.equal(h.calls[0].path, '/api/v1/limits');
  assert.equal(h.calls[1].path, '/api/v1/recipes');
  assert.match(h.calls[0].options.headers.get('Authorization'), /^Bearer t+$/);
  assert.match(h.elements.get('recipe-limits').textContent, /40–96 °C/);
  assert.equal(h.buttons('edit').length, 1);
  assert.equal(h.elements.get('brew-recipe').children.length, 1);
  assert.equal(h.elements.get('brew-recipe').value, 'v60');
});

test('editor supports one to five stages and posts the JSON contract', async () => {
  const saved = { id: 'nova', name: 'Nova', temperature_c: 90, stage_count: 5,
    stages: Array.from({ length: 5 }, () => ({ volume_ml: 20, flow_ml_s: 4, wait_s: 10 })) };
  const h = await harness([response(201, saved)], ['recipes.js']);
  const e = h.elements;
  assert.equal(h.context.window.CoffeeRecipes.stageCount, 1);
  assert.equal(h.stageButtons()[0].disabled, true, 'single stage cannot be removed');
  for (let i = 0; i < 6; i += 1) await e.get('recipe-add-stage').dispatch('click');
  assert.equal(h.context.window.CoffeeRecipes.stageCount, 5);
  assert.equal(e.get('recipe-add-stage').disabled, true);
  e.get('recipe-id').value = 'nova';
  e.get('recipe-name').value = 'Nova';
  e.get('recipe-temperature').value = '90';
  const inputs = h.stageInputs();
  assert.equal(inputs.length, 15);
  inputs.forEach((input, i) => { input.value = ['20', '4', '10'][i % 3]; });
  await e.get('recipe-form').dispatch('submit');
  assert.equal(h.calls[0].path, '/api/v1/recipes');
  assert.equal(h.calls[0].options.method, 'POST');
  const body = JSON.parse(h.calls[0].options.body);
  assert.equal(body.stages.length, 5);
  assert.deepEqual(body.stages[4], { volume_ml: 20, flow_ml_s: 4, wait_s: 10 });
  assert.equal(e.get('recipe-form-status').textContent, 'Receita salva.');
  assert.equal(e.get('recipe-id').readOnly, true, 'after save the form edits the stored recipe');
});

test('server validation error keeps the edition and marks the field', async () => {
  const h = await harness([response(422, { error: { code: 'invalid_recipe', field: 'stages[0].flow_ml_s', reason: 'range' } })], ['recipes.js']);
  const e = h.elements;
  e.get('recipe-id').value = 'x1';
  e.get('recipe-name').value = 'Teste';
  e.get('recipe-temperature').value = '93';
  const [volume, flow, wait] = h.stageInputs();
  volume.value = '50'; flow.value = '50'; wait.value = '0';
  await e.get('recipe-form').dispatch('submit');
  assert.equal(e.get('recipe-error').hidden, false);
  assert.match(e.get('recipe-error').textContent, /Etapa 1, vazão: fora dos limites/);
  assert.equal(flow.getAttribute('aria-invalid'), 'true');
  assert.equal(flow.focused, true);
  assert.equal(flow.value, '50', 'edition preserved');
  assert.equal(e.get('recipe-name').value, 'Teste');
});

test('network failure while saving preserves the form', async () => {
  const h = await harness(['offline'], ['recipes.js']);
  const e = h.elements;
  e.get('recipe-id').value = 'x1';
  e.get('recipe-name').value = 'Teste';
  e.get('recipe-temperature').value = '93';
  h.stageInputs().forEach((input) => { input.value = '5'; });
  await e.get('recipe-form').dispatch('submit');
  assert.match(e.get('recipe-error').textContent, /edição foi preservada/);
  assert.equal(e.get('recipe-id').value, 'x1');
});

test('local validation blocks empty fields without calling the API', async () => {
  const h = await harness([], ['recipes.js']);
  const e = h.elements;
  e.get('recipe-id').value = 'Inválido';
  await e.get('recipe-form').dispatch('submit');
  assert.equal(h.calls.length, 0);
  assert.equal(e.get('recipe-id').getAttribute('aria-invalid'), 'true');
});

test('deletion requires an explicit second confirmation', async () => {
  const h = await harness([
    response(200, limits), response(200, { selected: null, storage: 'ok', recipes: [v60] }),
    response(200, { status: 'deleted' })
  ], ['recipes.js']);
  await h.elements.get('recipes-refresh').dispatch('click');
  await h.buttons('delete')[0].dispatch('click');
  assert.equal(h.calls.length, 2, 'first click only asks for confirmation');
  assert.match(h.buttons('delete')[0].textContent, /Confirmar exclusão/);
  await h.buttons('keep')[0].dispatch('click');
  assert.match(h.buttons('delete')[0].textContent, /^Excluir/);
  await h.buttons('delete')[0].dispatch('click');
  await h.buttons('delete')[0].dispatch('click');
  assert.equal(h.calls[2].path, '/api/v1/recipes/v60');
  assert.equal(h.calls[2].options.method, 'DELETE');
  assert.equal(h.buttons('edit').length, 0);
});

test('selection uses PUT /api/v1/selection', async () => {
  const h = await harness([
    response(200, limits), response(200, { selected: null, storage: 'ok', recipes: [v60] }),
    response(200, { recipe_id: 'v60' })
  ], ['recipes.js']);
  await h.elements.get('recipes-refresh').dispatch('click');
  await h.buttons('select')[0].dispatch('click');
  assert.equal(h.calls[2].options.method, 'PUT');
  assert.deepEqual(JSON.parse(h.calls[2].options.body), { recipe_id: 'v60' });
  assert.equal(h.buttons('select')[0].disabled, true);
});

const runningStatus = {
  state: 'dispensing', fault: 'none', active: true, recipe_id: 'v60', stage_index: 1, stage_count: 3,
  progress: 0.42, temperature_c: 92.4, target_temperature_c: 93, flow_ml_s: 5.1, stage_volume_ml: 20,
  dispensed_ml: 120, total_volume_ml: 300, wait_remaining_s: 0, heater_duty: 0.3, pump_duty: 0.5,
  sensors: { valid: true, temperature_valid: true, flow_valid: true, water_valid: true, water_present: true, sampled_at_ms: 1 }
};

test('panel shows every RF04 field and invalid readings explicitly', async () => {
  const errorStatus = { ...runningStatus, state: 'error', fault: 'sensor', active: false, temperature_c: null, flow_ml_s: null };
  const h = await harness([response(200, runningStatus), response(200, errorStatus)], ['brew.js']);
  const e = h.elements;
  await e.get('brew-monitor').dispatch('click');
  assert.equal(e.get('brew-state').textContent, 'Despejando');
  assert.equal(e.get('brew-stage').textContent, '2 de 3');
  assert.equal(e.get('brew-temperature').textContent, '92.4 °C');
  assert.equal(e.get('brew-target').textContent, '93.0 °C');
  assert.match(e.get('brew-volume').textContent, /120.0 mL de 300.0 mL/);
  assert.equal(e.get('brew-flow').textContent, '5.1 mL/s');
  assert.equal(e.get('brew-progress-text').textContent, '42%');
  assert.equal(e.get('brew-fault').textContent, 'Nenhuma');
  assert.equal(e.get('brew-cancel').disabled, false);
  assert.equal(e.get('brew-start').disabled, true);
  await h.runTimer();
  assert.equal(e.get('brew-state').textContent, 'Falha');
  assert.match(e.get('brew-fault').textContent, /sensor/i);
  assert.equal(e.get('brew-temperature').textContent, 'leitura indisponível');
  assert.equal(e.get('brew-temperature').classList.contains('error'), true);
  assert.equal(e.get('brew-ack').disabled, false);
  assert.match(e.get('brew-message').textContent, /interrompido por falha/);
  assert.equal(e.get('brew-message').classList.contains('error'), true);
});

test('loss of connection never sends commands and recovers on reconnection', async () => {
  const h = await harness([response(200, runningStatus), 'offline', 'offline', response(200, runningStatus)], ['brew.js']);
  const e = h.elements;
  await e.get('brew-monitor').dispatch('click');
  await h.runTimer();
  await h.runTimer();
  assert.match(e.get('brew-message').textContent, /O preparo continua no equipamento/);
  await h.runTimer();
  assert.equal(e.get('brew-message').textContent, 'Comunicação restabelecida.');
  assert.ok(h.calls.every((c) => c.path === '/api/v1/status' && !c.options.method), 'only status reads');
});

test('start, cancel and acknowledge send explicit POST commands', async () => {
  const idle = { ...runningStatus, state: 'idle', active: false, recipe_id: null, stage_index: null, stage_count: 0 };
  const cancelled = { ...runningStatus, state: 'cancelled', active: false };
  const h = await harness([response(202, runningStatus), response(200, cancelled), response(200, idle)], ['brew.js']);
  const e = h.elements;
  e.get('brew-recipe').value = 'v60';
  await e.get('brew-start').dispatch('click');
  assert.equal(h.calls[0].path, '/api/v1/brew/start');
  assert.equal(h.calls[0].options.method, 'POST');
  assert.deepEqual(JSON.parse(h.calls[0].options.body), { recipe_id: 'v60' });
  await e.get('brew-cancel').dispatch('click');
  assert.equal(h.calls[1].path, '/api/v1/brew/cancel');
  assert.match(e.get('brew-message').textContent, /saídas foram desligadas/);
  await e.get('brew-ack').dispatch('click');
  assert.equal(h.calls[2].path, '/api/v1/brew/acknowledge');
  assert.equal(e.get('brew-state').textContent, 'Em espera');
  assert.equal(e.get('brew-start').disabled, false);
});

test('start refusal is visible', async () => {
  const h = await harness([response(503, { error: { code: 'limits_not_configured' } })], ['brew.js']);
  h.elements.get('brew-recipe').value = 'v60';
  await h.elements.get('brew-start').dispatch('click');
  assert.match(h.elements.get('brew-message').textContent, /limites ainda não foram aprovados/);
  assert.equal(h.elements.get('brew-message').classList.contains('error'), true);
});

test('heater permission toggle posts the choice and reverts on refusal', async () => {
  const idle = { ...runningStatus, state: 'idle', active: false, heater_permitted: true };
  const h = await harness([response(200, idle), response(409, { error: { code: 'brew_active' } })], ['brew.js']);
  const e = h.elements;
  e.get('brew-heater').checked = true;
  await e.get('brew-heater').dispatch('change');
  assert.equal(h.calls[0].path, '/api/v1/brew/heater');
  assert.deepEqual(JSON.parse(h.calls[0].options.body), { permitted: true });
  assert.equal(e.get('brew-heater').checked, true);
  assert.match(e.get('brew-outputs').textContent, /Resistência 30% · Bomba 50%/);
  e.get('brew-heater').checked = false;
  await e.get('brew-heater').dispatch('change');
  assert.equal(e.get('brew-heater').checked, true, 'reverts when refused');
  assert.match(e.get('brew-message').textContent, /durante um preparo/);
});
