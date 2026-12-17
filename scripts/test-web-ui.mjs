import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import vm from 'node:vm';
import test from 'node:test';

class FakeClassList {
  constructor() { this.values = new Set(); }
  add(value) { this.values.add(value); }
  remove(value) { this.values.delete(value); }
  contains(value) { return this.values.has(value); }
  toggle(value, force) {
    const shouldAdd = force === undefined ? !this.values.has(value) : Boolean(force);
    if (shouldAdd) this.values.add(value);
    else this.values.delete(value);
    return shouldAdd;
  }
}

class FakeElement {
  constructor(tagName = 'div', id = '') {
    this.tagName = tagName.toUpperCase();
    this.id = id;
    this.children = [];
    this.listeners = new Map();
    this.classList = new FakeClassList();
    this.textContent = '';
    this.value = '';
    this.type = '';
    this.name = '';
    this.checked = false;
    this.disabled = false;
    this.required = false;
    this.hidden = false;
    this.attributes = {};
  }
  addEventListener(type, callback) {
    const list = this.listeners.get(type) || [];
    list.push(callback);
    this.listeners.set(type, list);
  }
  async dispatch(type, extra = {}) {
    const event = { preventDefault() { this.defaultPrevented = true; }, ...extra };
    for (const listener of this.listeners.get(type) || []) await listener(event);
    return event;
  }
  appendChild(child) { this.children.push(child); return child; }
  append(...children) { this.children.push(...children); }
  replaceChildren(...children) { this.children = [...children]; }
  querySelectorAll(selector) {
    const match = selector.match(/^input\[name="([^"]+)"\]$/);
    if (!match) return [];
    const result = [];
    const visit = (element) => {
      if (element.tagName === 'INPUT' && element.name === match[1]) result.push(element);
      element.children.forEach(visit);
    };
    this.children.forEach(visit);
    return result;
  }
  focus() { this.focused = true; }
}

const ids = [
  'api-token', 'status-button', 'device-status', 'mode-scan', 'mode-manual', 'scan-panel', 'manual-panel',
  'scan-button', 'scan-progress-wrap', 'scan-status', 'network-options', 'network-list', 'network-form',
  'ssid', 'wifi-password', 'show-password', 'manual-open-wrap', 'manual-open', 'connect-button',
  'connection-progress-wrap', 'connection-status', 'form-error'
];

function response(status, payload) {
  return { ok: status >= 200 && status < 300, status, async json() { return payload; } };
}

async function createHarness(responses) {
  const elements = new Map(ids.map((id) => [id, new FakeElement(id === 'network-form' ? 'form' : 'div', id)]));
  elements.get('mode-scan').checked = true;
  elements.get('mode-scan').value = 'scan';
  elements.get('mode-manual').value = 'manual';
  elements.get('api-token').value = 't'.repeat(40);

  const calls = [];
  const document = {
    getElementById(id) { return elements.get(id) || null; },
    createElement(tagName) { return new FakeElement(tagName); }
  };
  let timerId = 0;
  const timers = new Map();
  const window = {
    setTimeout(callback, delay) { timerId += 1; timers.set(timerId, callback); return timerId; },
    clearTimeout(id) { timers.delete(id); }
  };
  const context = {
    document,
    window,
    Headers,
    TextEncoder,
    fetch: async (path, options) => {
      calls.push({ path, options });
      const next = responses.shift();
      if (!next) throw new Error('Unexpected fetch');
      return next;
    }
  };
  const source = await readFile(new URL('../firmware/data/app.js', import.meta.url), 'utf8');
  vm.runInNewContext(source, context, { filename: 'app.js' });
  return {
    elements, calls,
    async runNextTimer() {
      const next = timers.entries().next();
      assert.equal(next.done, false, 'Expected a scheduled timer');
      const [id, callback] = next.value;
      timers.delete(id);
      await callback();
    }
  };
}

test('scan, selection of protected network and submission clear the password', async () => {
  const harness = await createHarness([
    response(200, { status: 'done', networks: [{ ssid: 'Casa WiFi', rssi: -51, secured: true }] }),
    response(202, { status: 'accepted', sta_state: 'waiting' })
  ]);
  const e = harness.elements;

  await e.get('scan-button').dispatch('click');
  assert.equal(e.get('scan-status').textContent.includes('concluída'), true);
  const radios = e.get('network-list').querySelectorAll('input[name="network-choice"]');
  assert.equal(radios.length, 1);
  radios[0].checked = true;
  await radios[0].dispatch('change');

  assert.equal(e.get('wifi-password').disabled, false);
  assert.equal(e.get('wifi-password').required, true);
  e.get('wifi-password').value = 'senha-segura';
  await e.get('network-form').dispatch('submit');

  assert.equal(harness.calls.length, 2);
  assert.equal(harness.calls[1].path, '/api/v1/network/config');
  assert.equal(harness.calls[1].options.method, 'PUT');
  assert.deepEqual(JSON.parse(harness.calls[1].options.body), { ssid: 'Casa WiFi', password: 'senha-segura' });
  assert.equal(e.get('wifi-password').value, '');
  assert.equal(e.get('connection-progress-wrap').hidden, false);
});

test('manual open network submits an empty password and keeps the password field disabled', async () => {
  const harness = await createHarness([
    response(202, { status: 'accepted', sta_state: 'waiting' })
  ]);
  const e = harness.elements;
  e.get('mode-manual').checked = true;
  await e.get('mode-manual').dispatch('change');
  e.get('ssid').value = 'Rede aberta';
  e.get('manual-open').checked = true;
  await e.get('manual-open').dispatch('change');

  assert.equal(e.get('wifi-password').disabled, true);
  await e.get('network-form').dispatch('submit');
  assert.equal(JSON.parse(harness.calls[0].options.body).password, '');
  assert.equal(e.get('wifi-password').value, '');
});

test('API errors are visible and the password is cleared after a rejected request', async () => {
  const harness = await createHarness([
    response(422, { error: { code: 'invalid_network_config' } })
  ]);
  const e = harness.elements;
  e.get('mode-manual').checked = true;
  await e.get('mode-manual').dispatch('change');
  e.get('ssid').value = 'Rede segura';
  e.get('wifi-password').value = 'senha-correta';
  await e.get('network-form').dispatch('submit');
  assert.equal(e.get('form-error').hidden, false);
  assert.match(e.get('form-error').textContent, /senha/i);
  assert.equal(e.get('wifi-password').value, '');
  assert.equal(e.get('connect-button').disabled, false);
});

test('frontend does not persist credentials or write them to console logs', async () => {
  const source = await readFile(new URL('../firmware/data/app.js', import.meta.url), 'utf8');
  const html = await readFile(new URL('../firmware/data/index.html', import.meta.url), 'utf8');
  assert.doesNotMatch(source, /localStorage|sessionStorage|console\s*\./);
  assert.match(html, /id="wifi-password"[^>]*autocomplete="off"/s);
  assert.match(html, /role="alert"/);
  assert.match(html, /aria-live="polite"/);
  assert.match(html, /name="network-mode"/);
  assert.match(html, /class="skip-link"/);
  const ids = new Set([...html.matchAll(/\bid="([^"]+)"/g)].map((match) => match[1]));
  const labelTargets = [...html.matchAll(/<label[^>]*\bfor="([^"]+)"/g)].map((match) => match[1]);
  assert.ok(['api-token', 'ssid', 'wifi-password', 'show-password'].every((id) => ids.has(id) && labelTargets.includes(id)));
  const css = await readFile(new URL('../firmware/data/style.css', import.meta.url), 'utf8');
  assert.match(css, /@media \(max-width: 36rem\)/);
  assert.match(css, /min-height: 2\.9rem/);
});


test('wrong Wi-Fi password produces a visible connection error after status polling', async () => {
  const harness = await createHarness([
    response(202, { status: 'accepted', sta_state: 'waiting' }),
    response(200, { mode: 'ap+sta', ap_active: true, sta_state: 'waiting', connected: false, last_error: 'auth_failed' })
  ]);
  const e = harness.elements;
  e.get('mode-manual').checked = true;
  await e.get('mode-manual').dispatch('change');
  e.get('ssid').value = 'Casa WiFi';
  e.get('wifi-password').value = 'senha-incorreta';
  await e.get('network-form').dispatch('submit');
  await harness.runNextTimer();

  assert.equal(e.get('connection-progress-wrap').hidden, true);
  assert.match(e.get('connection-status').textContent, /senha pode estar incorreta/i);
  assert.equal(e.get('connection-status').classList.contains('error'), true);
  assert.equal(e.get('wifi-password').value, '');
});

test('a connected status ends the progress state successfully', async () => {
  const harness = await createHarness([
    response(202, { status: 'accepted', sta_state: 'waiting' }),
    response(200, { mode: 'ap+sta', ap_active: true, sta_state: 'connected', connected: true, last_error: 'none' })
  ]);
  const e = harness.elements;
  e.get('mode-manual').checked = true;
  await e.get('mode-manual').dispatch('change');
  e.get('ssid').value = 'Casa WiFi';
  e.get('wifi-password').value = 'senha-correta';
  await e.get('network-form').dispatch('submit');
  await harness.runNextTimer();

  assert.equal(e.get('connection-progress-wrap').hidden, true);
  assert.match(e.get('connection-status').textContent, /estabelecida com sucesso/i);
  assert.equal(e.get('connect-button').disabled, false);
});


test('empty scan displays guidance to retry or enter the SSID manually', async () => {
  const harness = await createHarness([
    response(200, { status: 'done', networks: [] })
  ]);
  const e = harness.elements;
  await e.get('scan-button').dispatch('click');
  assert.equal(e.get('network-options').hidden, false);
  assert.match(e.get('network-list').children[0].textContent, /nenhuma rede visível/i);
  assert.equal(e.get('mode-manual').disabled, false);
});
