import { test } from 'node:test'
import assert from 'node:assert/strict'
import { once } from 'node:events'
import { WebSocket } from 'ws'
import { createApp } from '../server/app.ts'
import { protocol } from '../src/protocol.ts'

const origin = 'https://tanks.sterkowitz.com'
async function instance(t) {
  const app = createApp({ origin, revision: '123' })
  app.server.listen(0, '127.0.0.1')
  await once(app.server, 'listening')
  t.after(() => app.close())
  const address = '127.0.0.1:' + app.server.address().port
  return { base: 'http://' + address, endpoint: 'ws://' + address + '/ws' }
}
async function client(url) {
  const ws = new WebSocket(url, { origin })
  ws.sendJson = (m) => ws.send(JSON.stringify({ version: protocol, ...m }))
  const q = []
  ws.on('message', (data) => q.push(JSON.parse(data)))
  ws.take = async (type, filter = () => true) => {
    const until = Date.now() + 4000
    while (Date.now() < until) {
      const i = q.findIndex((m) => m.type === type && filter(m))
      if (i >= 0) return q.splice(i, 1)[0]
      await new Promise((resolve) => setTimeout(resolve, 10))
    }
    throw new Error('No ' + type + ' message')
  }
  await once(ws, 'open', { signal: AbortSignal.timeout(4000) })
  return ws
}
test('HTTP serves only the game and liveness, same-origin upgrade required', async (t) => {
  const { base, endpoint } = await instance(t)
  assert.equal((await fetch(base)).status, 200)
  assert.equal((await fetch(base + '/index.html', { method: 'HEAD' })).status, 200)
  assert.equal((await fetch(base, { method: 'POST' })).status, 405)
  assert.equal((await fetch(base, { headers: { 'If-None-Match': '"123"' } })).status, 304)
  assert.deepEqual(await (await fetch(base + '/healthz')).json(), { ok: true, revision: '123', protocol })
  for (const item of ['.env', 'server.cjs', 'package.json', 'deploy', 'index.html.gz', 'ws', 'assets/'])
    assert.equal((await fetch(base + '/' + item)).status, 404)
  const client = new WebSocket(endpoint, { origin: 'https://example.org' })
  await assert.rejects(once(client, 'open'), /403/)
})
test('bad messages cannot crash another crew or change its session', async (t) => {
  const { endpoint } = await instance(t)
  const good = await client(endpoint)
  good.sendJson({ type: 'create', tank: 'jumbo' })
  good.sendJson({ type: 'select', tank: 'sherman' })
  good.sendJson({ type: 'conditions', winter: true, tactical: true })
  await good.take('welcome')
  assert.equal((await good.take('room', (r) => r.room.winter)).room.members[0].tank, 'sherman')
  for (const bad of ['{', 'a'.repeat(1300), Buffer.from([1, 2])]) {
    const trouble = await client(endpoint)
    const closed = once(trouble, 'close', { signal: AbortSignal.timeout(3000) })
    trouble.send(bad)
    await closed
  }
  const stale = await client(endpoint)
  stale.sendJson({ version: 0, type: 'create' })
  assert.equal((await stale.take('error')).fatal, true)
  good.sendJson({ type: 'select', tank: 'stuart' })
  assert.equal((await good.take('room', (r) => r.room.members[0].tank === 'stuart')).room.members.length, 1)
  good.close()
})
test('four actual WebSockets see identical combat while a separate room remains isolated', async (t) => {
  const { endpoint } = await instance(t)
  const [host, b, c, d, separate] = await Promise.all(Array.from({ length: 5 }, () => client(endpoint)))
  const players = [host, b, c, d]
  for (const p of [host, separate]) p.sendJson({ type: 'create', name: 'Eagle', tank: 'sherman' })
  const { code } = await host.take('welcome')
  assert.notEqual((await separate.take('welcome')).code, code)
  for (const [p, tank] of [
    [b, 'stuart'],
    [c, 'jumbo'],
    [d, 'sherman'],
  ]) {
    p.sendJson({ type: 'join', tank, code })
    await p.take('welcome')
  }
  await host.take('room', (m) => m.room.members.length === 4)
  host.sendJson({ type: 'start' })
  for (const p of players) assert.equal((await p.take('frame')).enemies.length, 14)
  host.sendJson({
    type: 'input',
    input: { throttle: 0, steer: 0, fire: true, target: { x: 0.1, z: 27 }, ammo: 'AP', high: false },
  })
  const results = await Promise.all(players.map((p) => p.take('frame', (f) => f.kills === 1)))
  for (const event of results) {
    assert.deepEqual(event, results[0])
    assert.equal(event.allies[0].fired, 1)
    assert.equal(event.enemies[0].hp, 0)
    assert.ok(event.effects.some((e) => e.type === 'kill'))
  }
  separate.sendJson({ type: 'select', tank: 'jumbo' })
  const alone = await separate.take('room', (msg) => msg.room.members[0].tank === 'jumbo')
  assert.equal(alone.room.members.length, 1)
  assert.equal(alone.room.inBattle, false)
  const saved = await d.take('room', (r) => r.room.inBattle)
  assert.equal(saved.room.members[3].tank, 'sherman')
  for (const p of [...players, separate]) p.close()
})
