// Exercise the same packed service that handles browser and Windows crews.
// The clients have no privileged commands or direct access to simulation state.
import test from 'node:test'
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { createServer } from 'node:net'
import { setTimeout as delay } from 'node:timers/promises'
import { WebSocket } from 'ws'

const actions = {
  choose: 0,
  start: 4,
  lobby: 5,
  shoot: 6,
  transfer: 12,
  use: 13,
  equip: 15,
  crouch: 16,
  fire: 17,
}
function command(rev, action, n = 0) {
  const msg = Buffer.alloc(16)
  msg[0] = 4
  msg.writeUInt16LE(rev, 1)
  msg[3] = action
  msg.writeFloatLE(n, 4)
  return msg
}
function motion(rev, type, forward = 0) {
  const m = Buffer.alloc(28)
  m[0] = type
  m.writeUInt16LE(rev, 1)
  m.writeFloatLE(forward, 4)
  return m
}
function read(packet) {
  const size = packet.readUInt16LE(1)
  assert.ok(size > 400 && size <= 1600 && size + 3 <= packet.length)
  const b = packet.subarray(3, 3 + size)
  assert.equal(b[0], 1)
  let offset = 19
  const people = Array.from({ length: 6 }, () => {
    const role = b[offset] - 1,
      dead = b[offset + 1],
      seat = b[offset + 2] - 1,
      next = b[offset + 3] - 1
    const transfer = next < 0 ? 0 : b.readFloatLE(offset + 4)
    offset += next < 0 ? 4 : 8
    return { role, dead, seat, next, transfer }
  })
  const feet = Array.from({ length: 3 }, () => {
    const f = {
      stance: b[offset],
      kit: b[offset + 1],
      task: b[offset + 2],
      gun: b[offset + 3] - 1,
      travel: b.readFloatLE(offset + 30),
    }
    offset += 62 + (f.task === 3 ? 12 : 0)
    return f
  })
  for (let i = 0; i < 3; i++) offset += b[offset] ? 17 : 1
  return {
    slot: b[1],
    rev: b.readUInt16LE(6),
    round: b.readUInt16LE(8),
    host: b[10],
    active: b[11],
    result: b[12],
    ready: b.readUInt16LE(13),
    tick: b.readUInt16LE(15),
    bodies: b[17],
    mines: b[18],
    people,
    feet,
    distance: b.readFloatLE(offset + 24),
    shots: b.readUInt16LE(offset + 117),
  }
}
test('one life Ambush over real private rooms', { timeout: 36000 }, async (t) => {
  const reserve = createServer().listen(0, '127.0.0.1')
  await once(reserve, 'listening')
  const port = reserve.address().port
  reserve.close()
  await once(reserve, 'close')
  const app = spawn(process.execPath, ['--max-old-space-size=192', 'dist/server.cjs'], {
    windowsHide: true,
    env: {
      ...process.env,
      PORT: String(port),
      NODE_ENV: 'production',
      PUBLIC_ORIGIN: 'https://tanks.sterkowitz.com',
    },
    stdio: ['ignore', 'pipe', 'inherit'],
  })
  const sockets = new Set()
  t.after(async () => {
    for (const ws of sockets) ws.terminate()
    if (app.exitCode === null) {
      const done = once(app, 'exit')
      app.kill()
      await done
    }
  })
  await once(app.stdout, 'data', { signal: AbortSignal.timeout(7000) })
  const health = await fetch('http://127.0.0.1:' + port + '/healthz').then((r) => r.json())
  assert.equal(health.ambush, 1)
  const open = async (code = '', legacy = false, reject = 0) => {
    const socket = new WebSocket('ws://127.0.0.1:' + port + '/patrol', {
      headers: { 'X-Forest-Patrol': 'windows' },
    })
    sockets.add(socket)
    const user = { socket, code: '', error: 0, events: [], latest: null }
    socket.on('message', (b) => {
      if (b[0] === 8) user.error = b[1]
      if (b[0] === 1) {
        assert.equal(b[10], 33)
        user.code = b.subarray(2, 10).toString()
      }
      if (b[0] === 7) user.events.push(b[3])
      if (b[0] === 5 || b[0] === 6) user.latest = read(b)
    })
    socket.on('close', () => sockets.delete(socket))
    await once(socket, 'open')
    const hello = Buffer.alloc(legacy ? 6 : 7)
    hello[0] = 1
    hello[1] = health.windows
    hello.writeUInt32LE(2307142139, 2)
    if (!legacy) hello[6] = code ? 32 : 33
    socket.send(Buffer.concat([hello, Buffer.from(code)]))
    user.wait = async (check, timeout = 3500) => {
      const until = performance.now() + timeout
      while (performance.now() < until) {
        if (user.latest && check(user.latest)) return user.latest
        if (user.error || socket.readyState === 3) throw Error('Room closed ' + user.error)
        await delay(10)
      }
      throw Error('Ambush timed out at ' + check + ' on ' + JSON.stringify(user.latest))
    }
    user.act = (key, n = 0) => socket.send(command(user.latest.rev, actions[key], n))
    user.quit = async () => {
      const closed = once(socket, 'close')
      socket.send(Buffer.of(2))
      await closed
    }
    if (reject) {
      if (socket.readyState !== 3) await once(socket, 'close')
      assert.equal(user.error, reject)
      return
    }
    await user.wait(() => true)
    if (code) assert.equal(user.code, code)
    return user
  }
  const a = await open()
  a.act('start')
  const b = await open(a.code)
  assert.equal(b.latest.people[1].role, 3)
  assert.equal(b.latest.active, 0)
  await open(a.code, true, 1)
  const g = await open(a.code),
    d = await open(a.code),
    c = await open(a.code),
    e = await open(a.code)
  await open(a.code, false, 3)
  const lobby = await a.wait((s) => s.people.every((p) => p.role >= 0))
  assert.deepEqual(
    lobby.people.map((p) => p.role),
    [0, 3, 1, 4, 2, 5]
  )
  b.act('start')
  await delay(125)
  assert.equal(a.latest.active, 0)
  a.act('start')
  await c.wait((s) => s.active && s.ready)
  await open(a.code, false, 8)
  await b.wait((s) => s.active && !s.ready, 5200)
  b.act('shoot')
  b.socket.send(motion(b.latest.rev, 3, 1))
  b.act('use')
  await a.wait((s) => s.feet[0].gun === 0)
  assert.equal(a.latest.distance, 0)
  assert.equal(a.latest.shots, 0)
  b.act('fire')
  await delay(140)
  assert.ok(g.events.includes(8))
  g.act('shoot')
  await e.wait((s) => s.shots === 1)
  await g.quit()
  await a.wait((s) => s.bodies === 2)
  a.act('transfer', 1)
  const clearing = await b.wait((s) => s.people[0].next === 1)
  assert.ok(clearing.people[0].transfer > 5)
  c.act('transfer', 1)
  await delay(230)
  assert.equal(c.latest.people[4].next, -1)
  await open(a.code, false, 8)
  await a.wait((s) => s.people[0].seat === 1 && !s.bodies, 6200)
  a.act('lobby')
  await delay(155)
  assert.equal(b.latest.active, 1)
  await a.quit()
  await b.wait((s) => s.host === 1)
  await c.quit()
  await b.wait((s) => s.result === 3)
  assert.equal(e.latest.active, 1)
  b.act('lobby')
  await b.wait((s) => !s.active)
  await d.quit()
  await e.quit()
  const fresh = await open(b.code)
  assert.equal(fresh.latest.host, 1)
  assert.equal(fresh.latest.people[0].role, 0)
  await fresh.quit()
  await b.quit()
  await open(a.code, false, 2)
})
