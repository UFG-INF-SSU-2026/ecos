const { test } = require('node:test');
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const ts = require('typescript');

const source = readFileSync(path.join(__dirname, '../src/api.ts'), 'utf8');
const compiled = ts.transpileModule(source, {
  compilerOptions: { module: ts.ModuleKind.CommonJS, target: ts.ScriptTarget.ES2022 },
}).outputText;

function client(response) {
  const exports = {};
  const calls = [];
  vm.runInNewContext(compiled, {
    exports, process: { env: { EXPO_PUBLIC_API_URL: 'https://api.example.test' } }, __DEV__: true,
    AbortController, setTimeout, clearTimeout,
    fetch: async (...args) => { calls.push(args); return response; },
  });
  return { ...exports, calls };
}

test('retorna JSON e preserva a autenticacao da requisicao', async () => {
  const api = client(Response.json({ devices: [{ id: 'esp32-mesa-01' }] }));
  const result = await api.request('/devices', 'session-test');
  assert.equal(result.devices[0].id, 'esp32-mesa-01');
  assert.equal(api.calls[0][0], 'https://api.example.test/api/v1/devices');
  assert.equal(api.calls[0][1].headers.Authorization, 'Bearer session-test');
});

test('explica HTML de erro 502 sem expor a pagina ou erro de parse', async () => {
  const api = client(new Response('<html>Bad Gateway</html>', { status: 502, headers: { 'Content-Type': 'text/html' } }));
  await assert.rejects(api.request('/devices'), error => {
    assert.match(error.message, /API indisponível \(HTTP 502\)/);
    assert.match(error.message, /Docker e o túnel/);
    assert.doesNotMatch(error.message, /<html>|Unexpected character|JSON Parse/);
    return true;
  });
});

test('explica HTML de rota 404', async () => {
  const api = client(new Response('<!DOCTYPE html>Cannot GET /api/v1/breaks', { status: 404, headers: { 'Content-Type': 'text/html' } }));
  await assert.rejects(api.request('/breaks'), /Endereço da API não encontrado \(HTTP 404\)/);
});

test('HTML do proxy com status 401 nao e tratado como sessao expirada da API', async () => {
  const api = client(new Response('<html>Proxy login</html>', { status: 401, headers: { 'Content-Type': 'text/html' } }));
  await assert.rejects(api.request('/devices'), error => {
    assert.equal(error instanceof api.ApiError, false);
    assert.match(error.message, /página em vez de JSON \(HTTP 401\)/);
    return true;
  });
});

test('preserva mensagem e status de sessao expirada em JSON', async () => {
  const api = client(Response.json({ error: 'Entre novamente.' }, { status: 401 }));
  await assert.rejects(api.request('/devices'), error => {
    assert.equal(error instanceof api.ApiError, true);
    assert.equal(error.status, 401);
    assert.equal(error.message, 'Entre novamente.');
    return true;
  });
});

test('informa JSON malformado mesmo com Content-Type correto', async () => {
  const api = client(new Response('{invalido', { headers: { 'Content-Type': 'application/json' } }));
  await assert.rejects(api.request('/devices'), /A API retornou JSON inválido \(HTTP 200\)/);
});

test('aceita respostas JSON com sufixo e respostas 204 sem corpo', async () => {
  const json = client(new Response('{"ok":true}', { headers: { 'Content-Type': 'application/problem+json; charset=utf-8' } }));
  assert.equal((await json.request('/devices')).ok, true);
  const empty = client(new Response(null, { status: 204 }));
  assert.equal(await empty.request('/auth/logout', 'session-test', {}), undefined);
});
