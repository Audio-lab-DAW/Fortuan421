// The built-in Assistant on the Claude API, only on the owner's own Mac (task AS, 4 Dec 2026).
//
// The key lives in the macOS Keychain (service "Fortuan 4:2:1 Assistant") and never leaves this process: the page only gets
// text, tool calls, token counts and errors (al:as-* IPC, accepted only from the main window's top frame). The key is typed
// into a small window of its own (as-key-preload.js), never into the page. No key in the app, the repository, a project,
// the update feed, logs or reports; errors are redacted.
// Windows: the Credential Manager comes later (KEYSTORE.win32 is a stub). Linux: not supported (tests use a memory store).
// Spend: tokens per answer and a month total (userData/as-usage.json, no key in it); a "Monthly stop" in dollars blocks
// calls once the estimate reaches it; a 4xx about credit or billing answers { code: 'credit' } so the page falls back.
'use strict';
const fs = require('fs');
const path = require('path');
const https = require('https');
const http = require('http');
const { execFile } = require('child_process');

const SERVICE = 'Fortuan 4:2:1 Assistant', ACCOUNT = 'claude-api-key';
const API_VERSION = '2023-06-01';
// $ per million tokens (input, output), platform.claude.com/docs/en/about-claude/pricing, 4 Dec 2026. Unknown models count as the dearest.
const PRICES = {
  'claude-sonnet-5-5': [2, 10], 'claude-opus-5-5': [4, 20], 'claude-haiku-5-5': [0.1, 0.5], 'claude-fable-5-2': [8, 40],
  'claude-opus-5': [5, 25], 'claude-sonnet-5': [2, 10], 'claude-haiku-4-5': [1, 5]
};
const MODELS = ['claude-sonnet-5-5', 'claude-haiku-5-5', 'claude-opus-5-5', 'claude-fable-5-2'];
const DEFAULTS = { model: 'claude-sonnet-5-5', stopUsd: 200, touchId: true, maxTokens: 2048, provider: 'claude', pmodels: {}, customBase: '' };
// Other AI providers (live fix, 6 Dec 2026): one OpenAI-compatible path (chat/completions, streamed, function calling). The page keeps
// speaking the Claude format; asOai converts both ways here. Keys: one Keychain entry per provider (account '<id>-api-key').
const PROVIDERS = {
  claude: { name: 'Claude (Anthropic API)', kind: 'anthropic', key: true, free: false, model: 'claude-sonnet-5-5', models: MODELS, hint: 'sk-ant-…', site: 'platform.claude.com' },
  gemini: { name: 'Google Gemini (free key)', kind: 'openai', base: 'https://generativelanguage.googleapis.com/v1beta/openai', key: true, free: true, model: 'gemini-2.5-flash', models: ['gemini-2.5-flash', 'gemini-2.5-flash-lite', 'gemini-2.5-pro'], hint: 'AIza…', site: 'aistudio.google.com/apikey' },
  groq: { name: 'Groq (free key, Llama)', kind: 'openai', base: 'https://api.groq.com/openai/v1', key: true, free: true, model: 'llama-3.3-70b-versatile', models: ['llama-3.3-70b-versatile', 'llama-3.1-8b-instant', 'openai/gpt-oss-120b'], hint: 'gsk_…', site: 'console.groq.com/keys' },
  openrouter: { name: 'OpenRouter (free models)', kind: 'openai', base: 'https://openrouter.ai/api/v1', key: true, free: true, model: 'meta-llama/llama-3.3-70b-instruct:free', models: ['meta-llama/llama-3.3-70b-instruct:free', 'deepseek/deepseek-chat-v3-0324:free', 'qwen/qwen3-235b-a22b:free'], hint: 'sk-or-…', site: 'openrouter.ai/keys' },
  ollama: { name: 'Ollama (free, offline on this Mac)', kind: 'openai', base: 'http://127.0.0.1:11434/v1', key: false, free: true, model: 'llama3.1:8b', models: ['llama3.1:8b', 'qwen2.5:7b', 'mistral-nemo'], hint: '', site: 'ollama.com' },
  openai: { name: 'ChatGPT (OpenAI API, paid)', kind: 'openai', base: 'https://api.openai.com/v1', key: true, free: false, model: 'gpt-5-mini', models: ['gpt-5-mini', 'gpt-5', 'gpt-4.1-mini'], hint: 'sk-…', site: 'platform.openai.com/api-keys' },
  custom: { name: 'Other (OpenAI-compatible address)', kind: 'openai', base: '', key: 'optional', free: true, model: '', models: [], hint: 'optional', site: '' }
};
const acctOf = (prov) => (!prov || prov === 'claude') ? ACCOUNT : prov + '-api-key';
const asValidOther = k => typeof k === 'string' && /^[A-Za-z0-9_\-.:]{12,400}$/.test(k.trim());

function asCost(model, inTok, outTok) {
  let p = PRICES[model];
  if (model === 'claude-haiku-5-5' && inTok > 100000) p = [0.5, 2.5];
  if (!p) p = [10, 50];
  return (inTok * p[0] + outTok * p[1]) / 1e6;
}
function asRedact(s, key) {
  s = String(s == null ? '' : s);
  if (key) s = s.split(key).join('[key]');
  return s.replace(/sk-ant-[A-Za-z0-9_\-]{6,}/g, '[key]').replace(/\b(?:sk-[A-Za-z0-9_\-]{8,}|gsk_[A-Za-z0-9]{8,}|AIza[A-Za-z0-9_\-]{8,})/g, '[key]').slice(0, 600);
}
const asValidKey = k => typeof k === 'string' && /^sk-ant-[A-Za-z0-9_\-]{20,300}$/.test(k.trim());

// ---- key stores ----
function macStore(run) {
  run = run || ((cmd, args, input) => new Promise((res) => {
    const p = execFile(cmd, args, { timeout: 15000 }, (err, out) => res({ code: err ? (err.code || 1) : 0, out: String(out || '') }));
    if (input != null) { p.stdin.end(input); }
  }));
  return {
    supported: true, where: "your Mac's Keychain",
    async get(a) { a = a || ACCOUNT; const r = await run('/usr/bin/security', ['find-generic-password', '-a', a, '-s', SERVICE, '-w']); const k = r.code === 0 ? r.out.trim() : ''; return (a === ACCOUNT ? asValidKey(k) : asValidOther(k)) ? k : null; },
    async set(k, a) {   // the key goes in on stdin (interactive mode), never on a command line other processes could see; keys are checked against a strict pattern first
      a = a || ACCOUNT;
      const r = await run('/usr/bin/security', ['-i'], `add-generic-password -U -a ${a} -s "${SERVICE}" -l "${SERVICE}" -D "AI API key" -w ${k}\n`);
      if (r.code !== 0) return false;
      return (await this.get(a)) === k;
    },
    async del(a) { a = a || ACCOUNT; await run('/usr/bin/security', ['delete-generic-password', '-a', a, '-s', SERVICE]); return !(await this.get(a)); }
  };
}
function memStore() { const m = {}; return { supported: true, where: 'memory (test)', async get(a) { return m[a || ACCOUNT] || null; }, async set(x, a) { m[a || ACCOUNT] = x; return true; }, async del(a) { delete m[a || ACCOUNT]; return true; } }; }
const winStub = { supported: false, where: 'Windows Credential Manager (later)', async get() { return null; }, async set() { return false; }, async del() { return true; } };   // TODO task AS-W: CredWrite/CredRead
const noStore = { supported: false, where: 'not on this system', async get() { return null; }, async set() { return false; }, async del() { return true; } };

// ---- one streamed Messages API call ----
function asStream({ base, ca, key, body, signal, onText }) {
  return new Promise((resolve) => {
    const u = new URL('/v1/messages', base || 'https://api.anthropic.com');
    const mod = u.protocol === 'http:' ? http : https;
    const data = Buffer.from(JSON.stringify(Object.assign({}, body, { stream: true })));
    const out = { content: [], stopReason: null, usage: { in: 0, out: 0 } };
    let done = false; const fin = (r) => { if (!done) { done = true; resolve(r); } };
    const req = mod.request(u, { method: 'POST', ca: ca || undefined, headers: { 'content-type': 'application/json', 'x-api-key': key, 'anthropic-version': API_VERSION, 'content-length': data.length } }, (res) => {
      if (res.statusCode >= 400) {
        let t = ''; res.setEncoding('utf8'); res.on('data', c => { t += c; });
        res.on('end', () => { let j = null; try { j = JSON.parse(t); } catch (e) { j = null; } fin(asErr(res.statusCode, j && j.error ? j.error : { message: t }, key)); });
        return;
      }
      res.setEncoding('utf8'); let buf = '', partial = {};
      const ev = (name, j) => {
        if (name === 'message_start' && j.message && j.message.usage) { const us = j.message.usage; out.usage.in = (us.input_tokens || 0) + (us.cache_creation_input_tokens || 0) + (us.cache_read_input_tokens || 0); out.usage.out = us.output_tokens || 0; }
        else if (name === 'content_block_start') { const b = j.content_block || {}; out.content[j.index] = b.type === 'tool_use' ? { type: 'tool_use', id: b.id, name: b.name, input: {} } : b.type === 'text' ? { type: 'text', text: b.text || '' } : null; partial[j.index] = ''; }
        else if (name === 'content_block_delta') { const b = out.content[j.index], d = j.delta || {}; if (!b) return; if (d.type === 'text_delta') { b.text += d.text || ''; onText && onText(d.text || ''); } else if (d.type === 'input_json_delta') partial[j.index] += d.partial_json || ''; }
        else if (name === 'content_block_stop') { const b = out.content[j.index]; if (b && b.type === 'tool_use') { try { b.input = partial[j.index] ? JSON.parse(partial[j.index]) : {}; } catch (e) { b.input = {}; } } }
        else if (name === 'message_delta') { if (j.delta && j.delta.stop_reason) out.stopReason = j.delta.stop_reason; if (j.usage && j.usage.output_tokens != null) out.usage.out = j.usage.output_tokens; if (j.usage && j.usage.input_tokens) out.usage.in = j.usage.input_tokens; }
        else if (name === 'error') fin(Object.assign(asErr(500, j.error || {}, key), { usage: out.usage }));
      };
      res.on('data', (c) => {
        buf += c; let i;
        while ((i = buf.indexOf('\n\n')) >= 0) {
          const blk = buf.slice(0, i); buf = buf.slice(i + 2); let name = '', dat = '';
          for (const ln of blk.split('\n')) { if (ln.startsWith('event:')) name = ln.slice(6).trim(); else if (ln.startsWith('data:')) dat += ln.slice(5).trim(); }
          if (!dat) continue; let j; try { j = JSON.parse(dat); } catch (e) { continue; } ev(name || j.type, j);
        }
      });
      res.on('end', () => { out.content = out.content.filter(Boolean); fin({ ok: true, ...out }); });
      res.on('error', (e) => fin({ ok: false, code: 'network', error: asRedact(e && e.message, key), usage: out.usage }));
    });
    req.on('error', (e) => fin(signal && signal.aborted ? { ok: false, code: 'stopped', error: 'Stopped.', usage: out.usage, content: out.content.filter(Boolean) } : { ok: false, code: 'network', error: asRedact(e && e.message, key) }));
    if (signal) { if (signal.aborted) { req.destroy(); return fin({ ok: false, code: 'stopped', error: 'Stopped.' }); } signal.addEventListener('abort', () => { req.destroy(new Error('stopped')); fin({ ok: false, code: 'stopped', error: 'Stopped.', usage: out.usage, content: out.content.filter(Boolean) }); }, { once: true }); }
    req.end(data);
  });
}
function asErr(status, e, key) {
  const msg = asRedact((e && e.message) || ('HTTP ' + status), key), ty = String(e && e.type || '');
  let code = 'api';
  if (status === 401) code = 'auth';
  else if (status === 429 || ty === 'rate_limit_error') code = /credit|billing|spend|balance|quota/i.test(msg) ? 'credit' : 'rate';
  else if (status === 529 || ty === 'overloaded_error') code = 'busy';
  else if (status >= 400 && status < 500 && (status === 402 || ty === 'billing_error' || /credit|billing|spend limit|balance|quota|payment/i.test(msg))) code = 'credit';
  return { ok: false, status, code, error: msg };
}

// ---- other providers: the Claude-format request converted to chat/completions and the streamed answer back ----
function asOaiMsgs(system, messages) {
  const out = []; if (system) out.push({ role: 'system', content: system });
  for (const m of messages || []) {
    if (typeof m.content === 'string') { out.push({ role: m.role, content: m.content }); continue; }
    const bl = Array.isArray(m.content) ? m.content : [], txt = bl.filter(b => b && b.type === 'text').map(b => b.text).join('');
    if (m.role === 'assistant') {
      const tc = bl.filter(b => b && b.type === 'tool_use').map(b => ({ id: b.id, type: 'function', function: { name: b.name, arguments: JSON.stringify(b.input || {}) } }));
      out.push(tc.length ? { role: 'assistant', content: txt || null, tool_calls: tc } : { role: 'assistant', content: txt });
    } else {
      for (const b of bl) if (b && b.type === 'tool_result') out.push({ role: 'tool', tool_call_id: b.tool_use_id, content: (b.is_error ? 'Error: ' : '') + (typeof b.content === 'string' ? b.content : JSON.stringify(b.content)) });
      if (txt) out.push({ role: 'user', content: txt });
    }
  }
  return out;
}
const asOaiTools = (tools) => Array.isArray(tools) && tools.length ? tools.map(t => ({ type: 'function', function: { name: t.name, description: t.description || '', parameters: t.input_schema || { type: 'object', properties: {} } } })) : undefined;
function asOaiStream({ base, ca, key, body, signal, onText }) {
  return new Promise((resolve) => {
    const u = new URL(base.replace(/\/+$/, '') + '/chat/completions'), mod = u.protocol === 'http:' ? http : https;
    const data = Buffer.from(JSON.stringify(body));
    const out = { content: [], stopReason: null, usage: { in: 0, out: 0 } }; let text = ''; const calls = [];
    let done = false; const fin = (r) => { if (!done) { done = true; resolve(r); } };
    const build = () => { const c = []; if (text) c.push({ type: 'text', text }); calls.forEach((x, i) => { if (!x || !x.name) return; let inp = {}; try { inp = x.args ? JSON.parse(x.args) : {}; } catch (e) { inp = {}; } c.push({ type: 'tool_use', id: x.id || ('call_' + i), name: x.name, input: inp }); }); return c; };
    const hd = { 'content-type': 'application/json', 'content-length': data.length, 'X-Title': 'Fortuan 4:2:1' }; if (key) hd.authorization = 'Bearer ' + key;
    const req = mod.request(u, { method: 'POST', ca: ca || undefined, headers: hd }, (res) => {
      if (res.statusCode >= 400) {
        let t = ''; res.setEncoding('utf8'); res.on('data', c => { t += c; });
        res.on('end', () => { let j = null; try { j = JSON.parse(t); } catch (e) { j = null; } const e = j && (Array.isArray(j) ? j[0] && j[0].error : j.error); fin(asErr(res.statusCode, typeof e === 'string' ? { message: e } : (e || { message: t }), key)); });
        return;
      }
      res.setEncoding('utf8'); let buf = '';
      res.on('data', (c) => {
        buf += c; let i;
        while ((i = buf.indexOf('\n')) >= 0) {
          const ln = buf.slice(0, i).trim(); buf = buf.slice(i + 1);
          if (!ln.startsWith('data:')) continue; const d = ln.slice(5).trim(); if (!d || d === '[DONE]') continue;
          let j; try { j = JSON.parse(d); } catch (e) { continue; }
          if (j.error) { fin(Object.assign(asErr(500, typeof j.error === 'string' ? { message: j.error } : j.error, key), { usage: out.usage })); continue; }
          if (j.usage) { out.usage.in = j.usage.prompt_tokens || out.usage.in; out.usage.out = j.usage.completion_tokens || out.usage.out; }
          const ch = j.choices && j.choices[0]; if (!ch) continue; const dl = ch.delta || ch.message || {};
          if (dl.content) { text += dl.content; onText && onText(dl.content); }
          (dl.tool_calls || []).forEach((tc, k) => { const ix = tc.index != null ? tc.index : calls.length + k; const x = calls[ix] || (calls[ix] = { id: '', name: '', args: '' }); if (tc.id) x.id = tc.id; if (tc.function) { if (tc.function.name) x.name = tc.function.name; if (tc.function.arguments) x.args += typeof tc.function.arguments === 'string' ? tc.function.arguments : JSON.stringify(tc.function.arguments); } });
          if (ch.finish_reason) out.stopReason = ch.finish_reason;
        }
      });
      res.on('end', () => { out.content = build(); out.stopReason = out.content.some(b => b.type === 'tool_use') ? 'tool_use' : 'end_turn'; fin({ ok: true, ...out }); });
      res.on('error', (e) => fin({ ok: false, code: 'network', error: asRedact(e && e.message, key), usage: out.usage }));
    });
    req.on('error', (e) => fin(signal && signal.aborted ? { ok: false, code: 'stopped', error: 'Stopped.', usage: out.usage, content: build() } : { ok: false, code: 'network', error: asRedact(e && e.message, key) }));
    if (signal) { if (signal.aborted) { req.destroy(); return fin({ ok: false, code: 'stopped', error: 'Stopped.' }); } signal.addEventListener('abort', () => { req.destroy(new Error('stopped')); fin({ ok: false, code: 'stopped', error: 'Stopped.', usage: out.usage, content: build() }); }, { once: true }); }
    req.end(data);
  });
}

// ---- the core, usable without Electron (desktop tests) ----
function asCore(o) {
  o = o || {};
  const store = o.store || noStore, dir = o.dir || null, now = o.now || (() => new Date());
  const runs = new Map();
  let unlocked = false;
  const rd = (f, d) => { if (!dir) return d; try { return Object.assign({}, d, JSON.parse(fs.readFileSync(path.join(dir, f), 'utf8'))); } catch (e) { return d; } };
  const wr = (f, j) => { if (!dir) return; try { fs.mkdirSync(dir, { recursive: true }); fs.writeFileSync(path.join(dir, f), JSON.stringify(j)); } catch (e) { /* read-only */ } };
  let settings = rd('as-settings.json', DEFAULTS), usage = rd('as-usage.json', { month: '', in: 0, out: 0, usd: 0, calls: 0 });
  const pv = () => PROVIDERS[settings.provider] || PROVIDERS.claude, pid = () => (PROVIDERS[settings.provider] ? settings.provider : 'claude');
  const mdl = (id) => id === 'claude' ? settings.model : ((settings.pmodels || {})[id] || PROVIDERS[id].model);
  const baseOf = (id) => id === 'custom' ? settings.customBase : (o.oaiBase || PROVIDERS[id].base);
  const keyFor = (id) => PROVIDERS[id].key ? store.get(acctOf(id)).catch(() => null) : Promise.resolve(null);
  const month = () => { const d = now(); return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0'); };
  const cur = () => { if (usage.month !== month()) usage = { month: month(), in: 0, out: 0, usd: 0, calls: 0 }; return usage; };
  const api = {
    async status() {
      const id = pid(), P = pv(), keys = {};
      for (const k of Object.keys(PROVIDERS)) keys[k] = PROVIDERS[k].key ? !!(await store.get(acctOf(k)).catch(() => null)) : false;
      const ready = P.key === true ? keys[id] : id === 'custom' ? !!settings.customBase : true;
      return { supported: !!store.supported || !P.key, where: store.where, hasKey: ready, keySaved: keys[id], unlocked: unlocked || !settings.touchId, model: mdl(id), stopUsd: settings.stopUsd, touchId: !!settings.touchId, maxTokens: settings.maxTokens, models: P.models.slice(), month: Object.assign({}, cur()), over: cur().usd >= settings.stopUsd,
        provider: id, customBase: settings.customBase || '', providers: Object.keys(PROVIDERS).map(k => ({ id: k, name: PROVIDERS[k].name, key: PROVIDERS[k].key, free: PROVIDERS[k].free, hint: PROVIDERS[k].hint, site: PROVIDERS[k].site, keySaved: keys[k], model: mdl(k) })) };
    },
    set(p) {
      p = p || {}; const s = Object.assign({}, settings);
      if (typeof p.provider === 'string' && PROVIDERS[p.provider]) s.provider = p.provider;
      const id = PROVIDERS[s.provider] ? s.provider : 'claude';
      if (typeof p.model === 'string' && /^[a-z0-9][a-z0-9.\-_:/@]{1,100}$/i.test(p.model.trim())) { if (id === 'claude') s.model = p.model.trim(); else s.pmodels = Object.assign({}, s.pmodels, { [id]: p.model.trim() }); }
      if (typeof p.customBase === 'string') { const b = p.customBase.trim(); if (!b) s.customBase = ''; else { try { const u = new URL(b); if (/^https?:$/.test(u.protocol)) s.customBase = u.href.replace(/\/+$/, ''); } catch (e) { /* not a URL */ } } }
      if (p.stopUsd != null && isFinite(+p.stopUsd)) s.stopUsd = Math.max(0, Math.min(10000, +p.stopUsd));
      if (p.touchId != null) s.touchId = !!p.touchId;
      if (p.maxTokens != null && isFinite(+p.maxTokens)) s.maxTokens = Math.max(256, Math.min(8192, Math.round(+p.maxTokens)));
      settings = s; wr('as-settings.json', settings); return api.status();
    },
    async setKey(k, prov) {
      k = String(k || '').trim(); prov = PROVIDERS[prov] ? prov : pid();
      if (!store.supported) return { ok: false, error: 'API keys can only be kept on a Mac for now.' };
      if (prov === 'claude' ? !asValidKey(k) : !asValidOther(k)) return { ok: false, error: prov === 'claude' ? 'That does not look like a Claude API key (it starts with sk-ant-).' : 'That does not look like an API key (letters, digits, - _ . : only).' };
      const ok = await store.set(k, acctOf(prov)).catch(() => false);
      return ok ? { ok: true } : { ok: false, error: 'The key could not be saved in ' + store.where + '.' };
    },
    async removeKey(prov) { prov = PROVIDERS[prov] ? prov : pid(); const ok = await store.del(acctOf(prov)).catch(() => false); unlocked = false; return { ok }; },
    async unlock(ask) { if (!settings.touchId || unlocked) return { ok: true }; const ok = ask ? await ask().catch(() => false) : false; if (ok) unlocked = true; return ok ? { ok: true } : { ok: false, code: 'locked', error: 'Touch ID or your password was not given.' }; },
    async test() {   // GET /v1/models costs nothing
      const id = pid(), P = pv();
      if (P.kind === 'openai') {   // other providers: GET <base>/models; the answer fills the page's model list
        const key = await keyFor(id), base = baseOf(id);
        if (P.key === true && !key) return { ok: false, code: 'nokey', error: 'No key saved.' };
        if (!base) return { ok: false, code: 'nobase', error: 'No address set.' };
        return new Promise((res) => {
          let u; try { u = new URL(base.replace(/\/+$/, '') + '/models'); } catch (e) { return res({ ok: false, code: 'nobase', error: 'The address is not valid.' }); }
          const mod = u.protocol === 'http:' ? http : https, hd = {}; if (key) hd.authorization = 'Bearer ' + key;
          const rq = mod.request(u, { method: 'GET', ca: o.ca || undefined, headers: hd }, (r) => { let t = ''; r.setEncoding('utf8'); r.on('data', c => { t += c; }); r.on('end', () => { let j = null; try { j = JSON.parse(t); } catch (e) { j = null; } if (r.statusCode < 400) return res({ ok: true, models: ((j && j.data) || []).map(m => String(m.id || '').replace(/^models\//, '')).filter(Boolean).slice(0, 300) }); res(asErr(r.statusCode, j && j.error ? (typeof j.error === 'string' ? { message: j.error } : j.error) : { message: t }, key)); }); });
          rq.on('error', e => res({ ok: false, code: 'network', error: asRedact(e && e.message, key) })); rq.setTimeout(20000, () => rq.destroy(new Error('timed out'))); rq.end();
        });
      }
      const key = await store.get().catch(() => null); if (!key) return { ok: false, code: 'nokey', error: 'No key saved.' };
      return new Promise((res) => {
        const u = new URL('/v1/models?limit=1', o.base || 'https://api.anthropic.com'), mod = u.protocol === 'http:' ? http : https;
        const rq = mod.request(u, { method: 'GET', ca: o.ca || undefined, headers: { 'x-api-key': key, 'anthropic-version': API_VERSION } }, (r) => { let t = ''; r.setEncoding('utf8'); r.on('data', c => { t += c; }); r.on('end', () => { if (r.statusCode < 400) return res({ ok: true }); let j = null; try { j = JSON.parse(t); } catch (e) { j = null; } res(asErr(r.statusCode, j && j.error ? j.error : { message: t }, key)); }); });
        rq.on('error', e => res({ ok: false, code: 'network', error: asRedact(e && e.message, key) })); rq.setTimeout(20000, () => rq.destroy(new Error('timed out'))); rq.end();
      });
    },
    // req: { id, system, messages, tools } -> one model turn: { ok, content, stopReason, usage, usd, month } or { ok:false, code, error }
    async send(req, onText, ask) {
      req = req || {}; const id = String(req.id || '');
      const pr = pid(), P = pv();
      if (P.kind === 'openai') {
        const key = await keyFor(pr), base = baseOf(pr), model = mdl(pr);
        if (P.key === true && !key) return { ok: false, code: 'nokey', error: 'No API key saved for ' + P.name + '.' };
        if (!base || !model) return { ok: false, code: 'nobase', error: 'Set the address and the model first.' };
        if (cur().usd >= settings.stopUsd) return { ok: false, code: 'stop', error: 'The monthly stop of $' + settings.stopUsd + ' is reached.', month: Object.assign({}, cur()) };
        if (key) { const u = await api.unlock(ask); if (!u.ok) return u; }
        const ctl = new AbortController(); if (id) runs.set(id, ctl);
        const body = { model, max_tokens: settings.maxTokens, stream: true, stream_options: { include_usage: true }, messages: asOaiMsgs(String(req.system || '').slice(0, 20000), Array.isArray(req.messages) ? req.messages : []), tools: asOaiTools(req.tools) };
        let r = await asOaiStream({ base, ca: o.ca, key, body, signal: ctl.signal, onText });
        if (!r.ok && r.status === 400 && /stream_options|include_usage/i.test(r.error || '')) { delete body.stream_options; r = await asOaiStream({ base, ca: o.ca, key, body, signal: ctl.signal, onText }); }
        runs.delete(id);
        if (!r.ok && r.code === 'credit') r.code = 'quota';   // a free provider's daily or minute limit: not the Claude month credit
        const us = r.usage || { in: 0, out: 0 }, usd = P.free ? 0 : asCost(PRICES[model] ? model : '?', us.in || 0, us.out || 0) * 0.2, m = cur();
        m.in += us.in || 0; m.out += us.out || 0; m.usd = +(m.usd + usd).toFixed(6); m.calls++; wr('as-usage.json', m);
        return Object.assign(r, { usage: us, usd, free: !!P.free, model, provider: pr, providerName: P.name, month: Object.assign({}, m) });
      }
      const key = await store.get().catch(() => null);
      if (!key) return { ok: false, code: 'nokey', error: 'No Claude API key saved.' };
      if (cur().usd >= settings.stopUsd) return { ok: false, code: 'stop', error: 'The monthly stop of $' + settings.stopUsd + ' is reached.', month: Object.assign({}, cur()) };
      const u = await api.unlock(ask); if (!u.ok) return u;
      const ctl = new AbortController(); if (id) runs.set(id, ctl);
      const body = { model: settings.model, max_tokens: settings.maxTokens, system: String(req.system || '').slice(0, 20000), messages: Array.isArray(req.messages) ? req.messages : [], tools: Array.isArray(req.tools) ? req.tools : undefined };
      const r = await asStream({ base: o.base, ca: o.ca, key, body, signal: ctl.signal, onText });
      runs.delete(id);
      const us = r.usage || { in: 0, out: 0 }, usd = asCost(settings.model, us.in || 0, us.out || 0), m = cur();
      m.in += us.in || 0; m.out += us.out || 0; m.usd = +(m.usd + usd).toFixed(6); m.calls++; wr('as-usage.json', m);
      return Object.assign(r, { usage: us, usd, model: settings.model, provider: 'claude', providerName: 'Claude', month: Object.assign({}, m) });
    },
    stop(id) { const c = runs.get(String(id || '')); if (c) { c.abort(); runs.delete(String(id)); return true; } return false; },
    _lock() { unlocked = false; }
  };
  return api;
}

// ---- Electron wiring ----
function setup({ ipcMain, app, BrowserWindow, mainWin }) {
  const { systemPreferences } = require('electron');
  const test = process.env.AL_AS_TEST === '1';
  const store = test ? memStore() : process.platform === 'darwin' ? macStore() : process.platform === 'win32' ? winStub : noStore;
  const core = asCore({ store, dir: app.getPath('userData'), base: test && process.env.AL_AS_API_BASE ? process.env.AL_AS_API_BASE : undefined });
  if (test) global.__asCore = core;   // desktop tests only (AL_AS_TEST=1)
  const own = (e) => { const w = mainWin && mainWin(); return !!(w && !w.isDestroyed() && e.sender === w.webContents && e.senderFrame === w.webContents.mainFrame); };
  const ask = async () => {
    if (test) return process.env.AL_AS_TEST_UNLOCK !== '0';
    if (process.platform !== 'darwin') return false;
    const why = 'use the Claude API key for the Assistant';
    try { if (systemPreferences.canPromptTouchID && systemPreferences.canPromptTouchID()) { await systemPreferences.promptTouchID(why); return true; } } catch (e) { /* cancelled or not enrolled: the password below */ }
    return new Promise((res) => execFile('/usr/bin/osascript', ['-e', 'do shell script "true" with prompt "Fortuan 4:2:1 wants to ' + why + '." with administrator privileges'], { timeout: 120000 }, (err) => res(!err)));
  };
  const H = (ch, f) => ipcMain.handle(ch, async (e, ...a) => { if (!own(e)) return { ok: false, code: 'denied', error: 'Only the Assistant panel may use this.' }; try { return await f(e, ...a); } catch (x) { return { ok: false, code: 'error', error: asRedact(x && x.message) }; } });
  H('al:as-status', () => core.status());
  H('al:as-set', (e, p) => core.set(p));
  H('al:as-remove', (e, prov) => core.removeKey(prov));
  H('al:as-test', () => core.test());
  H('al:as-unlock', () => core.unlock(ask));
  H('al:as-stop', (e, id) => core.stop(id));
  H('al:as-send', (e, req) => { const wc = e.sender, id = String(req && req.id || ''); return core.send(req, (t) => { try { if (!wc.isDestroyed()) wc.send('al:as-chunk', { id, text: t }); } catch (x) { /* window closed */ } }, ask); });
  // the key is typed into this small window, never into the page
  let kw = null;
  H('al:as-key-window', (e, prov) => new Promise((resolve) => {
    const st0 = PROVIDERS[prov] ? prov : null;
    if (kw && !kw.isDestroyed()) { kw.focus(); return resolve({ ok: false, code: 'open' }); }
    const parent = mainWin && mainWin();
    kw = new BrowserWindow({ width: 460, height: 230, resizable: false, minimizable: false, maximizable: false, parent: parent || undefined, modal: !!parent, title: (PROVIDERS[st0 || 'claude'] || PROVIDERS.claude).name + ' key', backgroundColor: '#14161c', show: false,
      webPreferences: { preload: path.join(__dirname, 'as-key-preload.js'), contextIsolation: true, nodeIntegration: false, sandbox: true, spellcheck: false } });
    let result = { ok: false, code: 'cancel' };
    const onSave = async (e, k) => { if (!kw || e.sender !== kw.webContents) return { ok: false }; const r = await core.setKey(k, st0 || undefined); if (r.ok) { result = { ok: true }; setTimeout(() => { try { kw.close(); } catch (x) { /* closed */ } }, 50); } return r; };
    ipcMain.removeHandler('al:as-key-save'); ipcMain.handle('al:as-key-save', onSave);
    kw.on('closed', () => { kw = null; ipcMain.removeHandler('al:as-key-save'); resolve(result); });
    kw.webContents.on('will-navigate', (ev) => ev.preventDefault());
    kw.webContents.setWindowOpenHandler(() => ({ action: 'deny' }));
    const P = PROVIDERS[st0 || 'claude'], pg = (!st0 || st0 === 'claude') ? KEYPAGE : KEYPAGE.replace('Paste the key you made in the Claude Console.', 'Paste your ' + P.name.replace(/ \(.*$/, '') + ' API key' + (P.site ? ' (from ' + P.site + ')' : '') + '.').replace('placeholder="sk-ant-…"', 'placeholder="' + (P.hint || '') + '"').replace(/<title>Claude API key<\/title>/, '<title>API key</title>');
    kw.loadURL('data:text/html;charset=utf-8,' + encodeURIComponent(pg)); kw.once('ready-to-show', () => kw.show());
  }));
  return core;
}
const KEYPAGE = `<!doctype html><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'"><title>Claude API key</title>
<style>body{margin:0;padding:18px 20px;background:#14161c;color:#e7e9ee;font:13px -apple-system,system-ui,sans-serif}p{margin:0 0 10px;color:#9aa1ad;line-height:1.4}input{width:100%;box-sizing:border-box;padding:8px 10px;border-radius:7px;border:1px solid #333845;background:#0d0f14;color:#fff;font:13px ui-monospace,Menlo,monospace}.r{display:flex;gap:8px;justify-content:flex-end;margin-top:14px}button{padding:6px 14px;border-radius:7px;border:1px solid #333845;background:#20242e;color:#e7e9ee;font:inherit}button.p{background:#3b6df0;border-color:#3b6df0}#m{color:#ff8a7a;min-height:16px;margin-top:8px}</style>
<p>Paste the key you made in the Claude Console. It is kept in your Mac's Keychain and only this app's Assistant uses it.</p>
<form id="f"><input id="k" type="password" autocomplete="off" spellcheck="false" placeholder="sk-ant-…" autofocus><div id="m"></div><div class="r"><button type="button" id="c">Cancel</button><button class="p">Save</button></div></form>
<script>const k=document.getElementById('k'),m=document.getElementById('m');document.getElementById('c').onclick=()=>window.close();document.getElementById('f').onsubmit=async e=>{e.preventDefault();m.textContent='Saving…';const r=await asKey.save(k.value);if(!r||!r.ok){m.textContent=(r&&r.error)||'Not saved.'}else{k.value='';m.textContent='Saved.'}};addEventListener('keydown',e=>{if(e.key==='Escape')window.close()})</script>`;

module.exports = { setup, asCore, asStream, asOaiStream, asOaiMsgs, PROVIDERS, asCost, asRedact, asErr, macStore, memStore, PRICES, MODELS, SERVICE };
