// Page web du transfert Wi-Fi.
#pragma once

static const char TRANSFER_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>zab-os</title>
<link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.5.2/css/all.min.css" referrerpolicy="no-referrer">
<style>
body{font:15px system-ui,sans-serif;background:#111;color:#eee;margin:0 auto;max-width:760px;padding:16px}
h1{font-size:20px;color:#fa0}
a{color:#6cf;cursor:pointer;text-decoration:none}
button{font:inherit;padding:6px 12px;margin:0 8px 8px 0;cursor:pointer;background:#2a2a2a;color:#eee;border:1px solid #555;border-radius:6px}
button:hover:not(:disabled){border-color:#fa0}
button:disabled{opacity:.4;cursor:default}
button i{margin-right:6px}
#drop{border:2px dashed #555;border-radius:8px;padding:20px;text-align:center;margin:12px 0}
#drop.over{border-color:#fa0}
table{width:100%;border-collapse:collapse}
td,th{padding:6px 4px;border-bottom:1px solid #333;text-align:left}
th{color:#999;font-weight:normal}
.check{width:26px}
.name{word-break:break-all}
.name i{width:22px;color:#fa0}
.size{text-align:right;white-space:nowrap;color:#999}
.actions{text-align:right;white-space:nowrap;width:1%}
.actions button{padding:3px 7px;margin:0 0 0 4px}
.actions button i{margin:0}
tr.cut .name{opacity:.45}
#status{min-height:20px;color:#fa0}
</style>
</head>
<body>
<h1>zab-os : <span data-t>Wi-Fi Transfer</span></h1>
<p id="path"></p>
<div>
<button id="pick"><i class="fa-solid fa-upload"></i><span data-t>Send files</span></button><button id="mkdir"><i class="fa-solid fa-folder-plus"></i><span data-t>New folder</span></button>
</div>
<div>
<button id="delete"><i class="fa-solid fa-trash"></i><span data-t>Delete</span></button><button id="cut"><i class="fa-solid fa-scissors"></i><span data-t>Cut</span></button><button id="copy"><i class="fa-solid fa-copy"></i><span data-t>Copy</span></button><button id="paste"><i class="fa-solid fa-paste"></i><span data-t>Paste</span></button>
<span id="info"></span>
</div>
<input id="files" type="file" multiple hidden>
<div id="drop" data-t>Drop files here</div>
<p id="status"></p>
<table>
<thead><tr><th class="check"><input id="all" type="checkbox" data-title="Select all"></th><th data-t>Name</th><th class="size" data-t>Size</th><th></th></tr></thead>
<tbody id="list"></tbody>
</table>
<script>
// LANG est ajoute par le Cardputer : l'anglais sert de cle
const t = (key, values) => (LANG[key] || key).replace(/\{(\w)\}/g, (all, name) => values[name]);
for (const e of document.querySelectorAll('[data-t]')) e.textContent = t(e.textContent);
for (const e of document.querySelectorAll('[data-title]')) e.title = t(e.dataset.title);
document.title = 'zab-os : ' + t('Wi-Fi Transfer');
let path = '/', busy = false, items = [], clip = null;
const picked = new Set();
const join = (folder, name) => (folder === '/' ? '' : folder) + '/' + name;
const parent = p => p.slice(0, p.lastIndexOf('/')) || '/';
const $ = id => document.getElementById(id);
const q = p => '?path=' + encodeURIComponent(p);
const same = (a, b) => a.toLowerCase() === b.toLowerCase();   // FAT
const say = text => $('status').textContent = text;

function size(n) {
  return n < 1024 ? n + ' B' : n < 1048576 ? Math.round(n / 1024) + ' KB' : (n / 1048576).toFixed(1) + ' MB';
}
function icon(name) {
  const i = document.createElement('i');
  i.className = 'fa-solid fa-' + name;
  return i;
}
function button(picture, title, action) {
  const b = document.createElement('button');
  b.title = title;
  b.setAttribute('aria-label', title);
  b.appendChild(icon(picture));
  b.onclick = action;
  return b;
}
function refreshButtons() {
  const none = !picked.size;
  $('delete').disabled = $('cut').disabled = $('copy').disabled = busy || none;
  $('paste').disabled = busy || !clip;
  $('pick').disabled = $('mkdir').disabled = busy;
  $('all').checked = items.length > 0 && picked.size === items.length;
  const parts = [];
  if (picked.size) parts.push(t('{n} selected', {n: picked.size}));
  if (clip) parts.push(t(clip.cut ? '{n} to move' : '{n} to copy', {n: clip.items.length}));
  $('info').textContent = parts.join(' - ');
}
function render() {
  $('list').textContent = '';
  if (path !== '/') {
    const tr = $('list').insertRow(), a = document.createElement('a');
    tr.insertCell();
    a.append(icon('turn-up'), ' ..');
    a.onclick = () => show(parent(path));
    const cell = tr.insertCell();
    cell.className = 'name';
    cell.appendChild(a);
    tr.insertCell();
    tr.insertCell();
  }
  for (const item of items) {
    const full = join(path, item.name), entry = {path: full, name: item.name, dir: item.dir};
    const tr = $('list').insertRow();
    if (clip && clip.cut && clip.items.some(c => c.path === full)) tr.className = 'cut';
    const box = document.createElement('input');
    box.type = 'checkbox';
    box.checked = picked.has(item.name);
    box.onchange = () => { box.checked ? picked.add(item.name) : picked.delete(item.name); refreshButtons(); };
    tr.insertCell().appendChild(box);

    const a = document.createElement('a');
    a.append(icon(item.dir ? 'folder' : 'file'), ' ' + item.name);
    if (item.dir) a.onclick = () => show(full);
    else a.href = '/api/file' + q(full);
    let cell = tr.insertCell();
    cell.className = 'name';
    cell.appendChild(a);

    cell = tr.insertCell();
    cell.className = 'size';
    cell.textContent = item.dir ? '' : size(item.size);

    cell = tr.insertCell();
    cell.className = 'actions';
    cell.append(
      button('pen', t('Rename'), () => rename(entry)),
      button('copy', t('Copy'), () => take([entry], false)),
      button('scissors', t('Cut'), () => take([entry], true)),
      button('trash', t('Delete'), () => erase([entry])));
    if (busy) cell.querySelectorAll('button').forEach(b => b.disabled = true);
  }
  refreshButtons();
}
async function show(to) {
  let found;
  try {
    const reply = await fetch('/api/list' + q(to));
    if (!reply.ok) { say(await reply.text()); return; }
    found = await reply.json();
  } catch (e) {
    say(t('Cannot read the folder') + ' : ' + e.message);
    return;
  }
  if (to !== path) picked.clear();
  path = to;
  items = found.sort((a, b) => (b.dir - a.dir) || a.name.localeCompare(b.name));
  for (const name of [...picked]) if (!items.some(i => i.name === name)) picked.delete(name);
  $('path').textContent = t('Destination') + ' : ' + path;
  $('drop').textContent = t('Drop files here to send them to {n}', {n: path});
  render();
}

// Une operation sur la carte ; renvoie "" ou le message d'erreur
async function call(what, data) {
  try {
    const reply = await fetch('/api/' + what, {method: 'POST', headers: {'X-Zab': '1'}, body: new URLSearchParams(data)});
    return reply.ok ? '' : await reply.text();
  } catch (e) {
    return t('Connection lost');
  }
}
// Enchaine les operations, puis relit le dossier
async function run(label, list, one) {
  if (busy) return;
  busy = true;
  render();
  const errors = [];
  for (let i = 0; i < list.length; i++) {
    say(label + ' ' + (i + 1) + '/' + list.length + ' : ' + list[i].name);
    const error = await one(list[i]);
    if (error) errors.push(list[i].name + ' : ' + error);
  }
  busy = false;
  say(errors.join(' - '));
  await show(path);
  refreshButtons();
}
const selected = () => items.filter(i => picked.has(i.name)).map(i => ({path: join(path, i.name), name: i.name, dir: i.dir}));

function take(list, cut) {
  if (busy || !list.length) return;
  clip = {items: list, cut};
  say(t('{n} item(s) ready : open a folder, then Paste', {n: list.length}));
  render();
}
function erase(list) {
  if (busy || !list.length) return;
  const what = list.length === 1 ? '"' + list[0].name + '"' : t('{n} items', {n: list.length});
  const warning = list.some(i => i.dir) ? '\n' + t('Folders are deleted with all their content.') : '';
  if (!confirm(t('Delete {n} from the SD card?', {n: what}) + warning + '\n' + t('This cannot be undone.'))) return;
  run(t('Deleting'), list, async item => {
    const error = await call('delete', {path: item.path});
    if (!error) {
      picked.delete(item.name);
      if (clip) {   // ce qui n'existe plus ne se colle plus
        clip.items = clip.items.filter(c => c.path !== item.path && !c.path.startsWith(item.path + '/'));
        if (!clip.items.length) clip = null;
      }
    }
    return error;
  });
}
function rename(item) {
  if (busy) return;
  const name = prompt(t('New name'), item.name);
  if (!name || name === item.name) return;
  run(t('Renaming'), [item], async () => {
    const error = await call('move', {path: item.path, to: join(path, name)});
    if (!error) clip = null;
    return error;
  });
}
// Nom libre pour une copie : "nom (copy).ext", "nom (copy 2).ext"...
function freeName(name, dir, taken) {
  const used = n => taken.some(t => same(t, n));
  if (!used(name)) return name;
  const dot = dir ? -1 : name.lastIndexOf('.');
  const stem = dot > 0 ? name.slice(0, dot) : name, ext = dot > 0 ? name.slice(dot) : '';
  let n = 1, next;
  do { next = stem + (n > 1 ? ' (copy ' + n + ')' : ' (copy)') + ext; n++; } while (used(next));
  return next;
}
function paste() {
  if (busy || !clip) return;
  const {items: list, cut} = clip, to = path, taken = items.map(i => i.name), left = [];
  run(t(cut ? 'Moving files' : 'Copying'), list, async item => {
    if (cut && same(parent(item.path), to)) return '';   // deja la
    if (item.dir && (same(to, item.path) || to.toLowerCase().startsWith(item.path.toLowerCase() + '/'))) {
      left.push(item);
      return t('A folder cannot go into itself');
    }
    // Deplacer n'invente pas un autre nom ; copier oui
    const name = cut ? item.name : freeName(item.name, item.dir, taken);
    const error = await call(cut ? 'move' : 'copy', {path: item.path, to: join(to, name)});
    if (error) left.push(item);
    else taken.push(name);
    return error;
  }).then(() => {
    if (cut) clip = left.length ? {items: left, cut} : null;
    render();
  });
}
function put(file, to, label) {
  return new Promise(done => {
    const x = new XMLHttpRequest();
    x.open('POST', '/api/upload' + q(join(to, file.name)));
    x.setRequestHeader('X-Zab', '1');
    x.setRequestHeader('Content-Type', 'application/octet-stream');
    x.upload.onprogress = e => say(label + ' : ' + Math.round(100 * e.loaded / (e.total || 1)) + ' %');
    x.onload = () => done(x.status === 200 ? '' : x.responseText);
    x.onerror = () => done(t('Connection lost'));
    x.send(file);
  });
}
async function send(files) {
  if (busy || !files.length) return;
  busy = true;
  render();
  const to = path, errors = [];
  for (let i = 0; i < files.length; i++) {
    const error = await put(files[i], to, (i + 1) + '/' + files.length + ' ' + files[i].name);
    if (error) errors.push(files[i].name + ' : ' + error);
  }
  busy = false;
  say(errors.length ? errors.join(' - ') : t('{n} file(s) sent', {n: files.length}));
  await show(path);
  refreshButtons();
}
$('pick').onclick = () => $('files').click();
$('files').onchange = e => { send([...e.target.files]); e.target.value = ''; };
$('mkdir').onclick = async () => {
  const name = prompt(t('Folder name'));
  if (!name) return;
  say(await call('mkdir' + q(join(path, name)), {}));
  show(path);
};
$('delete').onclick = () => erase(selected());
$('cut').onclick = () => take(selected(), true);
$('copy').onclick = () => take(selected(), false);
$('paste').onclick = paste;
$('all').onchange = e => {
  picked.clear();
  if (e.target.checked) items.forEach(i => picked.add(i.name));
  render();
};
const drop = $('drop');
addEventListener('dragover', e => { e.preventDefault(); drop.classList.add('over'); });
addEventListener('dragleave', () => drop.classList.remove('over'));
addEventListener('drop', e => { e.preventDefault(); drop.classList.remove('over'); send([...e.dataTransfer.files]); });
addEventListener('beforeunload', e => { if (busy) e.preventDefault(); });
show(path);
</script>
</body>
</html>
)HTML";
