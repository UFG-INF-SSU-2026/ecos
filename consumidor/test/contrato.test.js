// Testes de conformidade: os exemplos publicados em contrato/ devem continuar
// compatíveis com a validação implementada na API (e o v1 deve ser recusado).
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { validateEvent } = require('../src/domain');

const pasta = path.join(__dirname, '../../contrato');
const disponivel = fs.existsSync(pasta);
const opcoes = { skip: !disponivel && "pasta contrato/ fora do contexto (ex.: imagem Docker)" };
const lerJson = nome => JSON.parse(fs.readFileSync(path.join(pasta, nome), 'utf8'));

test('contrato/evento-v2.json é aceito pela API', opcoes, () => {
  const evento = lerJson('evento-v2.json');
  assert.deepEqual(validateEvent(evento, evento.deviceId), evento);
});

test('contrato/evento-v1.json (histórico) é recusado com 400', opcoes, () => {
  const evento = lerJson('evento-v1.json');
  assert.throws(() => validateEvent(evento, evento.deviceId), e => e.status === 400);
});

test('contrato/notificacao-websocket-v1.json mantém o vínculo com o evento de origem', opcoes, () => {
  const n = lerJson('notificacao-websocket-v1.json');
  assert.equal(n.eventType, 'study.break.notification');
  assert.equal(n.eventId, `notification-${n.sourceEventId}`);
  assert(Number.isFinite(Date.parse(n.createdAt)));
});
