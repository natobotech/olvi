/* OLVI optional UI — talks only to the local C service. */
(function () {
  'use strict';

  var $ = function (id) { return document.getElementById(id); };

  var currentFile = null;
  var currentBytes = null;

  function getJSON(url) {
    return fetch(url).then(function (r) { return r.json(); });
  }

  function postBytes(url, bytes) {
    return fetch(url, { method: 'POST', headers: { 'Content-Type': 'application/octet-stream' }, body: bytes })
      .then(function (r) { return r.json(); });
  }

  function setStatus(text, kind) {
    var el = $('convert-status');
    el.textContent = text || '';
    el.className = 'status' + (kind ? ' ' + kind : '');
  }

  function fmtBytes(n) {
    if (!n && n !== 0) return '—';
    if (n < 1024) return n + ' B';
    if (n < 1024 * 1024) return (n / 1024).toFixed(1) + ' KB';
    return (n / (1024 * 1024)).toFixed(1) + ' MB';
  }

  /* Tabs */
  Array.prototype.forEach.call(document.querySelectorAll('.tab'), function (tab) {
    tab.addEventListener('click', function () {
      Array.prototype.forEach.call(document.querySelectorAll('.tab'), function (t) { t.classList.remove('active'); });
      Array.prototype.forEach.call(document.querySelectorAll('.panel'), function (p) { p.classList.remove('active'); });
      tab.classList.add('active');
      $('panel-' + tab.dataset.tab).classList.add('active');
    });
  });

  /* File picking + drag/drop */
  var drop = $('dropzone');
  var input = $('file-input');

  $('choose-btn').addEventListener('click', function () { input.click(); });
  input.addEventListener('change', function () { if (input.files[0]) loadFile(input.files[0]); });
  ['dragenter', 'dragover'].forEach(function (ev) {
    drop.addEventListener(ev, function (e) { e.preventDefault(); drop.classList.add('over'); });
  });
  ['dragleave', 'drop'].forEach(function (ev) {
    drop.addEventListener(ev, function (e) { e.preventDefault(); drop.classList.remove('over'); });
  });
  drop.addEventListener('drop', function (e) {
    if (e.dataTransfer.files[0]) loadFile(e.dataTransfer.files[0]);
  });

  function showPreview(blob) {
    var img = $('preview-img');
    var empty = $('preview-empty');
    if (img.dataset.url) URL.revokeObjectURL(img.dataset.url);
    var url = URL.createObjectURL(blob);
    img.dataset.url = url;
    img.src = url;
    img.hidden = false;
    empty.hidden = true;
  }

  function clearPreview(msg) {
    var img = $('preview-img');
    var empty = $('preview-empty');
    if (img.dataset.url) { URL.revokeObjectURL(img.dataset.url); img.dataset.url = ''; }
    img.removeAttribute('src');
    img.hidden = true;
    empty.hidden = false;
    empty.textContent = msg || 'Preview will appear here.';
  }

  function loadFile(file) {
    currentFile = file;
    setStatus('Reading…');
    clearPreview('Decoding preview…');
    var reader = new FileReader();
    reader.onload = function () {
      currentBytes = new Uint8Array(reader.result);
      $('result').hidden = false;
      $('file-name').textContent = file.name;
      $('file-size').textContent = fmtBytes(file.size);
      $('info-format').textContent = '—';
      $('info-dims').textContent = '—';
      $('info-pixels').textContent = '—';
      $('info-bytes').textContent = '—';
      setStatus('');
      inspect();
    };
    reader.onerror = function () { setStatus('Could not read file.', 'error'); clearPreview('Could not read file.'); };
    reader.readAsArrayBuffer(file);
  }

  function inspect() {
    if (!currentBytes) return;
    var badge = $('detect-badge');
    badge.textContent = 'detecting…';
    badge.className = 'badge';
    setStatus('Detecting…');
    postBytes('/api/detect', currentBytes).then(function (d) {
      if (!d.ok || !d.detected) {
        badge.textContent = 'unknown';
        badge.className = 'badge warn';
        clearPreview('No preview (format not recognized).');
        setStatus(d.error || 'No enabled format recognized this file.', 'error');
        return;
      }
      badge.textContent = d.name + ' (' + d.confidence + '%)';
      badge.className = 'badge ok';
      return postBytes('/api/info', currentBytes).then(function (info) {
        if (!info.ok) {
          $('info-format').textContent = d.name || '—';
          $('info-dims').textContent = '—';
          $('info-pixels').textContent = '—';
          $('info-bytes').textContent = '—';
          clearPreview('No preview (decode not available for this format).');
          setStatus(info.error || 'Decode failed.', 'error');
          return;
        }
        $('info-format').textContent = info.name;
        $('info-dims').textContent = info.width + ' × ' + info.height;
        $('info-pixels').textContent = info.format;
        $('info-bytes').textContent = fmtBytes(info.bytes);
        setStatus('Rendering preview…');
        return fetch('/api/preview', { method: 'POST', headers: { 'Content-Type': 'application/octet-stream' }, body: currentBytes })
          .then(function (r) {
            var ct = r.headers.get('Content-Type') || '';
            if (ct.indexOf('image/png') === 0) return r.blob().then(function (blob) { showPreview(blob); setStatus('Ready to export.', 'ok'); });
            return r.json().then(function (j) { clearPreview('Preview unavailable.'); setStatus(j.error || 'Preview failed.', 'error'); });
          });
      });
    }).catch(function (e) { clearPreview('Preview unavailable.'); setStatus('Service error: ' + e.message, 'error'); });
  }

  $('export-btn').addEventListener('click', function () {
    if (!currentBytes) return;
    setStatus('Exporting…');
    fetch('/api/export', {
      method: 'POST',
      headers: { 'Content-Type': 'application/octet-stream' },
      body: currentBytes
    }).then(function (r) {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      var ct = r.headers.get('Content-Type') || '';
      if (ct.indexOf('application/json') === 0) {
        return r.json().then(function (j) { throw new Error(j.error || 'Export failed'); });
      }
      return r.blob().then(function (blob) {
        var url = URL.createObjectURL(blob);
        var a = document.createElement('a');
        a.href = url;
        a.download = (currentFile ? currentFile.name.replace(/\.[^.]+$/, '') : 'olvi') + '.png';
        document.body.appendChild(a);
        a.click();
        document.body.removeChild(a);
        URL.revokeObjectURL(url);
        setStatus('PNG saved.', 'ok');
      });
    }).catch(function (e) { setStatus('Export failed: ' + e.message, 'error'); });
  });

  /* Module catalog */
  function renderModules(data) {
    var host = $('module-cards');
    if (!data.ok) { host.innerHTML = '<p class="muted">Could not load catalog.</p>'; return; }
    host.innerHTML = '';
    data.modules.forEach(function (m) {
      var card = document.createElement('div');
      card.className = 'card';
      var ext = m.extensions ? m.extensions.replace(/,/g, ', ') : '';
      var action = '';
      var status = m.builtin ? 'built-in' : m.status;
      if (m.builtin) {
        action = '<span class="pill built-in">included</span>';
      } else if (m.status === 'planned') {
        action = '<span class="pill planned">not released</span>';
      } else if (m.installed) {
        action = '<button class="button small" data-remove="' + m.id + '">Remove</button>';
      } else {
        action = '<button class="button small primary" data-install="' + m.id + '">Download</button>';
      }

      card.innerHTML =
        '<h3></h3>' +
        '<p class="desc"></p>' +
        '<div class="meta meta-ext"></div>' +
        '<div class="meta meta-flag"></div>' +
        '<div class="row"><span class="pill ' + status + '">' + status + '</span>' +
        '<span class="spacer"></span>' + action + '</div>';
      card.querySelector('h3').textContent = m.name;
      card.querySelector('.desc').textContent = m.description;
      card.querySelector('.meta-ext').textContent = ext ? 'Extensions: ' + ext : 'Content-based detection';
      card.querySelector('.meta-flag').textContent = m.build_flag ? ('Build flag: ' + m.build_flag) : '';
      host.appendChild(card);
    });

    Array.prototype.forEach.call(host.querySelectorAll('[data-install]'), function (btn) {
      btn.addEventListener('click', function () { moduleAction('install', btn.dataset.install, btn); });
    });
    Array.prototype.forEach.call(host.querySelectorAll('[data-remove]'), function (btn) {
      btn.addEventListener('click', function () { moduleAction('remove', btn.dataset.remove, btn); });
    });
    $('modules-note').textContent = data.modules.some(function (m) { return m.installed && !m.builtin; })
      ? 'Downloaded packages are saved under the local modules directory. Rebuild OLVI with the flag in a package descriptor to use its decoder.'
      : '';
  }

  function refreshModules() {
    getJSON('/api/modules').then(renderModules).catch(function () {
      $('module-cards').innerHTML = '<p class="muted">Could not load catalog. Is the service running?</p>';
    });
  }

  function moduleAction(action, id, btn) {
    btn.disabled = true;
    btn.textContent = action === 'install' ? 'Downloading…' : 'Removing…';
    getJSON('/api/module/' + action + '?id=' + encodeURIComponent(id))
      .then(function (r) {
        if (!r.ok) throw new Error(r.error || 'Action failed');
        refreshModules();
      })
      .catch(function (e) {
        btn.disabled = false;
        btn.textContent = action === 'install' ? 'Download' : 'Remove';
        $('modules-note').textContent = e.message;
      });
  }

  /* Boot */
  getJSON('/api/status').then(function (s) {
    if (s.ok) $('version').textContent = s.version;
  }).catch(function () {});
  refreshModules();
})();
