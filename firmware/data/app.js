(() => {
  'use strict';

  const tokenInput = document.getElementById('api-token');
  const statusButton = document.getElementById('status-button');
  const scanButton = document.getElementById('scan-button');
  const scanStatus = document.getElementById('scan-status');
  const networkList = document.getElementById('network-list');
  const networkForm = document.getElementById('network-form');
  const ssidInput = document.getElementById('ssid');
  const passwordInput = document.getElementById('wifi-password');
  const message = document.getElementById('message');
  let scanTimer = null;

  function setMessage(text, isError = false) {
    message.textContent = text;
    message.classList.toggle('error', isError);
  }

  async function api(path, options = {}) {
    const token = tokenInput.value;
    if (!token) throw new Error('Informe o token de acesso.');
    const headers = new Headers(options.headers || {});
    headers.set('Authorization', `Bearer ${token}`);
    if (options.body) headers.set('Content-Type', 'application/json');
    const response = await fetch(path, { ...options, headers, cache: 'no-store', credentials: 'same-origin' });
    let payload = {};
    try { payload = await response.json(); } catch (_) { /* corpo inválido será tratado pelo status */ }
    if (!response.ok) {
      const code = payload && payload.error && payload.error.code;
      throw new Error(code || `HTTP ${response.status}`);
    }
    return payload;
  }

  async function refreshStatus() {
    try {
      const status = await api('/api/v1/network/status');
      setMessage(`AP: ${status.ap_active ? 'ativo' : 'inativo'} · STA: ${status.sta_state} · erro: ${status.last_error}`);
    } catch (error) {
      setMessage(`Não foi possível consultar o status: ${error.message}`, true);
    }
  }

  function renderNetworks(networks) {
    networkList.replaceChildren();
    networks.forEach((network) => {
      const item = document.createElement('li');
      const select = document.createElement('button');
      select.type = 'button';
      select.className = 'network-choice';
      select.textContent = `${network.ssid} · ${network.rssi} dBm · ${network.secured ? 'protegida' : 'aberta'}`;
      select.addEventListener('click', () => { ssidInput.value = network.ssid; });
      item.appendChild(select);
      networkList.appendChild(item);
    });
    if (!networks.length) {
      const empty = document.createElement('li');
      empty.textContent = 'Nenhuma rede visível encontrada.';
      networkList.appendChild(empty);
    }
  }

  async function pollScan() {
    try {
      const result = await api('/api/v1/network/scan');
      if (result.status === 'running') {
        scanStatus.textContent = 'Busca em andamento…';
        scanTimer = window.setTimeout(pollScan, 700);
      } else {
        scanStatus.textContent = 'Busca concluída.';
        renderNetworks(result.networks || []);
        scanButton.disabled = false;
      }
    } catch (error) {
      scanStatus.textContent = `Falha na busca: ${error.message}`;
      scanButton.disabled = false;
    }
  }

  statusButton.addEventListener('click', refreshStatus);

  scanButton.addEventListener('click', async () => {
    if (scanTimer !== null) window.clearTimeout(scanTimer);
    scanButton.disabled = true;
    networkList.replaceChildren();
    scanStatus.textContent = 'Iniciando busca…';
    try {
      const result = await api('/api/v1/network/scan?refresh=1');
      if (result.status === 'running') pollScan();
      else {
        scanStatus.textContent = 'Busca concluída.';
        renderNetworks(result.networks || []);
        scanButton.disabled = false;
      }
    } catch (error) {
      scanStatus.textContent = `Não foi possível iniciar a busca: ${error.message}`;
      scanButton.disabled = false;
    }
  });

  networkForm.addEventListener('submit', async (event) => {
    event.preventDefault();
    const config = { ssid: ssidInput.value, password: passwordInput.value };
    try {
      const result = await api('/api/v1/network/config', {
        method: 'PUT',
        body: JSON.stringify(config)
      });
      setMessage(`Configuração recebida (${result.status}). A conexão será tentada em segundo plano.`);
    } catch (error) {
      setMessage(`Não foi possível configurar a rede: ${error.message}`, true);
    } finally {
      passwordInput.value = '';
    }
  });
})();
