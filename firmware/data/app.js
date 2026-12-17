(() => {
  'use strict';

  const byId = (id) => document.getElementById(id);
  const tokenInput = byId('api-token');
  const statusButton = byId('status-button');
  const deviceStatus = byId('device-status');
  const scanMode = byId('mode-scan');
  const manualMode = byId('mode-manual');
  const scanPanel = byId('scan-panel');
  const manualPanel = byId('manual-panel');
  const scanButton = byId('scan-button');
  const scanProgressWrap = byId('scan-progress-wrap');
  const scanStatus = byId('scan-status');
  const networkOptions = byId('network-options');
  const networkList = byId('network-list');
  const networkForm = byId('network-form');
  const ssidInput = byId('ssid');
  const passwordInput = byId('wifi-password');
  const showPasswordInput = byId('show-password');
  const manualOpenWrap = byId('manual-open-wrap');
  const manualOpenInput = byId('manual-open');
  const connectButton = byId('connect-button');
  const connectionProgressWrap = byId('connection-progress-wrap');
  const connectionStatus = byId('connection-status');
  const formError = byId('form-error');

  let selectedNetwork = null;
  let scanTimer = null;
  let connectionTimer = null;
  let connectionPolls = 0;
  const maxConnectionPolls = 25;

  const apiErrors = {
    missing_token: 'Informe o token de acesso antes de consultar ou configurar a rede.',
    unauthorized: 'Token de acesso incorreto ou ausente. Confira o token e tente novamente.',
    authorization_not_configured: 'A autorização ainda não foi configurada no equipamento.',
    origin_forbidden: 'A solicitação foi recusada. Conecte-se ao ponto de acesso do equipamento e abra esta página por ele.',
    scan_busy: 'O equipamento está ocupado. Aguarde a operação atual e tente novamente.',
    scan_unavailable: 'O equipamento não conseguiu iniciar a busca de redes.',
    scan_failed: 'A busca de redes falhou. Tente novamente.',
    network_busy: 'O equipamento está ocupado com outra operação de rede. Aguarde e tente novamente.',
    invalid_network_config: 'Confira o nome da rede e a senha. SSID deve ter até 32 bytes e a senha deve estar vazia ou ter de 8 a 63 bytes.',
    network_unavailable: 'O equipamento não conseguiu iniciar a conexão.',
    invalid_json: 'Os dados do formulário não foram aceitos. Revise os campos e tente novamente.',
    payload_too_large: 'Os dados enviados excederam o limite aceito pelo equipamento.',
    unsupported_media_type: 'Formato de envio não aceito pelo equipamento.'
  };

  function friendlyError(code) {
    return apiErrors[code] || (code && /^[a-z_]+$/.test(code) ? `O equipamento recusou a solicitação (${code}).` : 'Não foi possível comunicar com o equipamento. Verifique a conexão e tente novamente.');
  }

  function setFormError(text) {
    formError.textContent = text;
    formError.hidden = !text;
  }

  function setScanMessage(text, isError = false) {
    scanStatus.textContent = text;
    scanStatus.classList.toggle('error', isError);
  }

  function setConnectionMessage(text, isError = false) {
    connectionStatus.textContent = text;
    connectionStatus.classList.toggle('error', isError);
  }

  async function api(path, options = {}) {
    const token = tokenInput.value;
    if (!token) throw new Error('missing_token');

    const headers = new Headers(options.headers || {});
    headers.set('Authorization', `Bearer ${token}`);
    if (options.body) headers.set('Content-Type', 'application/json');

    let response;
    try {
      response = await fetch(path, {
        ...options,
        headers,
        cache: 'no-store',
        credentials: 'same-origin',
        referrerPolicy: 'no-referrer'
      });
    } catch (_) {
      throw new Error('network_unreachable');
    }

    let payload = {};
    try { payload = await response.json(); } catch (_) { /* resposta sem JSON */ }
    if (!response.ok) {
      const code = payload && payload.error && payload.error.code;
      throw new Error(code || `http_${response.status}`);
    }
    return payload;
  }

  function describeWifiError(code) {
    const messages = {
      not_found: 'A rede não foi encontrada. Confirme o nome ou aproxime o equipamento do roteador.',
      auth_failed: 'A autenticação falhou. A senha pode estar incorreta. Confira-a e envie novamente.',
      timeout: 'A conexão excedeu o tempo limite. Verifique o sinal e tente novamente.',
      lost: 'A conexão com o roteador foi perdida. Verifique o roteador e tente novamente.',
      driver: 'O módulo Wi-Fi não conseguiu iniciar a conexão. Tente novamente.'
    };
    return messages[code] || 'A conexão não foi concluída. Confira a rede e tente novamente.';
  }

  function describeStatus(status) {
    const stateLabels = {
      idle: 'sem tentativa de conexão',
      waiting: 'aguardando tentativa',
      connecting: 'conectando',
      connected: 'conectado'
    };
    return `Ponto de acesso: ${status.ap_active ? 'ativo' : 'inativo'}. Rede Wi-Fi: ${stateLabels[status.sta_state] || 'estado desconhecido'}.`;
  }

  function stopConnectionPolling() {
    if (connectionTimer !== null) window.clearTimeout(connectionTimer);
    connectionTimer = null;
  }

  function stopScanPolling() {
    if (scanTimer !== null) window.clearTimeout(scanTimer);
    scanTimer = null;
  }

  function setProgress(element, visible) {
    element.hidden = !visible;
  }

  function updateCredentialMode() {
    const isManual = manualMode.checked;
    const isOpen = isManual ? manualOpenInput.checked : Boolean(selectedNetwork && !selectedNetwork.secured);
    const hasNetwork = isManual ? !ssidInput.disabled : Boolean(selectedNetwork);

    passwordInput.disabled = !hasNetwork || isOpen;
    passwordInput.required = hasNetwork && !isOpen;
    if (isOpen || !hasNetwork) passwordInput.value = '';

    manualOpenWrap.hidden = !isManual;
    manualOpenInput.disabled = !isManual;
    if (!isManual) manualOpenInput.checked = false;

    if (!hasNetwork) {
      passwordInput.disabled = true;
      passwordInput.required = false;
    }
  }

  function setMode() {
    const isManual = manualMode.checked;
    scanPanel.hidden = isManual;
    manualPanel.hidden = !isManual;
    ssidInput.disabled = !isManual;
    ssidInput.required = isManual;
    selectedNetwork = null;
    networkList.querySelectorAll('input[name="network-choice"]').forEach((radio) => { radio.checked = false; });
    if (isManual) ssidInput.focus();
    updateCredentialMode();
    setFormError('');
  }

  function selectNetwork(network) {
    selectedNetwork = network;
    passwordInput.value = '';
    updateCredentialMode();
    const security = network.secured ? 'rede protegida por senha' : 'rede aberta, sem senha';
    setConnectionMessage(`Rede selecionada: ${network.ssid} (${security}).`);
    setFormError('');
  }

  function renderNetworks(networks) {
    networkList.replaceChildren();
    selectedNetwork = null;
    updateCredentialMode();

    const validNetworks = Array.isArray(networks) ? networks.filter((network) =>
      network && typeof network.ssid === 'string' && network.ssid.length > 0 && typeof network.secured === 'boolean'
    ) : [];

    if (!validNetworks.length) {
      const empty = document.createElement('p');
      empty.className = 'hint';
      empty.textContent = 'Nenhuma rede visível encontrada. Tente buscar novamente ou informe o SSID manualmente.';
      networkList.appendChild(empty);
      networkOptions.hidden = false;
      return;
    }

    validNetworks.forEach((network, index) => {
      const label = document.createElement('label');
      label.className = 'network-option';
      const radio = document.createElement('input');
      radio.type = 'radio';
      radio.name = 'network-choice';
      radio.value = String(index);
      radio.addEventListener('change', () => selectNetwork(network));

      const details = document.createElement('span');
      const name = document.createElement('span');
      name.className = 'network-name';
      name.textContent = network.ssid;
      const meta = document.createElement('span');
      meta.className = 'network-meta';
      const signal = Number.isFinite(network.rssi) ? `${network.rssi} dBm` : 'sinal indisponível';
      meta.textContent = `${signal} · ${network.secured ? 'protegida' : 'aberta'}`;
      details.append(name, meta);
      label.append(radio, details);
      networkList.appendChild(label);
    });
    networkOptions.hidden = false;
  }

  async function pollScan() {
    try {
      const result = await api('/api/v1/network/scan');
      if (result.status === 'running') {
        setScanMessage('Buscando redes próximas…');
        scanTimer = window.setTimeout(pollScan, 700);
        return;
      }
      stopScanPolling();
      setProgress(scanProgressWrap, false);
      scanButton.disabled = false;
      setScanMessage('Busca concluída. Selecione uma rede ou informe o SSID manualmente.');
      renderNetworks(result.networks || []);
    } catch (error) {
      stopScanPolling();
      setProgress(scanProgressWrap, false);
      scanButton.disabled = false;
      setScanMessage(friendlyError(error.message), true);
    }
  }

  async function startScan() {
    stopScanPolling();
    scanButton.disabled = true;
    networkOptions.hidden = true;
    networkList.replaceChildren();
    selectedNetwork = null;
    updateCredentialMode();
    setProgress(scanProgressWrap, true);
    setScanMessage('Iniciando busca de redes…');
    try {
      const result = await api('/api/v1/network/scan?refresh=1');
      if (result.status === 'running') {
        setScanMessage('Buscando redes próximas…');
        scanTimer = window.setTimeout(pollScan, 700);
      } else {
        setProgress(scanProgressWrap, false);
        scanButton.disabled = false;
        setScanMessage('Busca concluída. Selecione uma rede ou informe o SSID manualmente.');
        renderNetworks(result.networks || []);
      }
    } catch (error) {
      setProgress(scanProgressWrap, false);
      scanButton.disabled = false;
      setScanMessage(friendlyError(error.message), true);
    }
  }

  async function refreshStatus() {
    statusButton.disabled = true;
    try {
      const status = await api('/api/v1/network/status');
      deviceStatus.textContent = `${describeStatus(status)} ${status.last_error && status.last_error !== 'none' ? describeWifiError(status.last_error) : ''}`.trim();
      deviceStatus.classList.toggle('error', Boolean(status.last_error && status.last_error !== 'none'));
    } catch (error) {
      deviceStatus.textContent = friendlyError(error.message);
      deviceStatus.classList.add('error');
    } finally {
      statusButton.disabled = false;
    }
  }

  async function pollConnection() {
    connectionPolls += 1;
    try {
      const status = await api('/api/v1/network/status');
      deviceStatus.textContent = describeStatus(status);
      deviceStatus.classList.remove('error');

      if (status.connected || status.sta_state === 'connected') {
        stopConnectionPolling();
        setProgress(connectionProgressWrap, false);
        connectButton.disabled = false;
        setConnectionMessage('Conexão Wi-Fi estabelecida com sucesso.');
        return;
      }

      if (status.last_error && status.last_error !== 'none') {
        stopConnectionPolling();
        setProgress(connectionProgressWrap, false);
        connectButton.disabled = false;
        setConnectionMessage(describeWifiError(status.last_error), true);
        return;
      }

      if (connectionPolls >= maxConnectionPolls) {
        stopConnectionPolling();
        setProgress(connectionProgressWrap, false);
        connectButton.disabled = false;
        setConnectionMessage('A tentativa ainda não foi confirmada. Consulte o status ou tente novamente.', true);
        return;
      }

      setConnectionMessage('Solicitação aceita. Aguardando o equipamento concluir a conexão…');
      connectionTimer = window.setTimeout(pollConnection, 1000);
    } catch (error) {
      stopConnectionPolling();
      setProgress(connectionProgressWrap, false);
      connectButton.disabled = false;
      setConnectionMessage(friendlyError(error.message), true);
    }
  }

  function getSelectedSsid() {
    if (manualMode.checked) return ssidInput.value;
    return selectedNetwork ? selectedNetwork.ssid : '';
  }

  function validateConfig(ssid, password, openNetwork) {
    if (!ssid || !ssid.trim()) return 'Informe o nome da rede Wi-Fi.';
    if (new TextEncoder().encode(ssid).length > 32) return 'O nome da rede deve ter até 32 bytes em UTF-8.';
    const passwordBytes = new TextEncoder().encode(password).length;
    if (!openNetwork && (passwordBytes < 8 || passwordBytes > 63)) return 'A senha deve ter de 8 a 63 bytes em UTF-8. Para uma rede aberta, marque a opção correspondente.';
    return '';
  }

  async function submitConfig(event) {
    event.preventDefault();
    stopConnectionPolling();
    setFormError('');

    const ssid = getSelectedSsid();
    const openNetwork = manualMode.checked ? manualOpenInput.checked : Boolean(selectedNetwork && !selectedNetwork.secured);
    const password = passwordInput.value;
    const validationMessage = validateConfig(ssid, password, openNetwork);
    if (validationMessage) {
      setFormError(validationMessage);
      if (manualMode.checked && (!ssid || !ssid.trim())) ssidInput.focus();
      else if (!manualMode.checked && !selectedNetwork) scanButton.focus();
      else if (!openNetwork) passwordInput.focus();
      return;
    }

    const config = { ssid, password: openNetwork ? '' : password };
    connectButton.disabled = true;
    setProgress(connectionProgressWrap, true);
    setConnectionMessage('Enviando configuração de rede…');
    connectionPolls = 0;

    try {
      const result = await api('/api/v1/network/config', {
        method: 'PUT',
        body: JSON.stringify(config)
      });
      config.password = '';
      passwordInput.value = '';
      setConnectionMessage(result.status === 'accepted'
        ? 'Configuração recebida. Aguardando conexão…'
        : 'Configuração recebida pelo equipamento.');
      connectionTimer = window.setTimeout(pollConnection, 500);
    } catch (error) {
      setProgress(connectionProgressWrap, false);
      connectButton.disabled = false;
      setFormError(friendlyError(error.message));
    } finally {
      config.password = '';
      passwordInput.value = '';
    }
  }

  statusButton.addEventListener('click', refreshStatus);
  scanButton.addEventListener('click', startScan);
  scanMode.addEventListener('change', setMode);
  manualMode.addEventListener('change', setMode);
  manualOpenInput.addEventListener('change', updateCredentialMode);
  showPasswordInput.addEventListener('change', () => {
    passwordInput.type = showPasswordInput.checked ? 'text' : 'password';
  });
  networkForm.addEventListener('submit', submitConfig);

  setMode();
  updateCredentialMode();
})();
