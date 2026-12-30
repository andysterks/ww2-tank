// Black-box the same standalone release that GitHub Actions uploads. Never
// use a production room, game server, client position or test-only RPC.
import test from 'node:test'
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { createServer } from 'node:net'
import { setTimeout as delay } from 'node:timers/promises'
import { WebSocket } from 'ws'

const version = 7
const layout = 4036440004
const hello = (code = '', protocol = version, forest = layout, steel = false) => {
  const packet = Buffer.alloc(steel ? 7 : 6)
  if (steel) packet[6] = 44
  packet[0] = 1
  packet[1] = protocol
  packet.writeUInt32LE(forest, 2)
  return Buffer.concat([packet, Buffer.from(code)])
}
function command(revision, action, x = 0) {
  const data = Buffer.alloc(16)
  data[0] = 4
  data.writeUInt16LE(revision, 1)
  data[3] = action
  data.writeFloatLE(x, 4)
  return data
}
function motion(revision, drive = 0, aim = 0, fire = false, guns = 0, bowYaw = 0, bowPitch = 0) {
  const data = Buffer.alloc(36)
  data[0] = 3
  data.writeUInt16LE(revision, 1)
  data[3] = (fire ? 4 : 0) | guns
  data.writeFloatLE(drive, 4)
  data.writeFloatLE(aim, 12)
  data.writeFloatLE(bowYaw, 28)
  data.writeFloatLE(bowPitch, 32)
  return data
}
function state(message) {
  const n = message.readUInt16LE(1)
  assert.ok(n <= 1000 && n + 3 <= message.length)
  const b = message.subarray(3, 3 + n)
  assert.equal(b[0], version)
  const war = 119 + 12 * b[118]
  const bow = war + 5
  const coax = bow + (b[bow] ? 2 : 6)
  const commander = coax + (b[coax] ? 2 : 6)
  return {
    serial: b.readUInt32LE(2),
    slot: b[1],
    seats: [...b.subarray(6, 9)].map((n) => n - 1),
    requests: [...b.subarray(9, 12)].map((n) => n - 1),
    revision: b.readUInt16LE(12),
    round: b.readUInt16LE(14),
    mission: b[16] + 1, // Snapshot::Number(c.mission, 1, 2) encodes the offset from Contact.
    view: b[17],
    underway: b[18],
    distance: b.readFloatLE(43),
    speed: b.readFloatLE(39),
    bearing: b.readFloatLE(92),
    shots: b.readUInt16LE(112),
    hits: b.readUInt16LE(114),
    loading: b.readFloatLE(104),
    enemies: b[war + 1] + 1,
    hp: b[war + 2],
    bow: b[bow],
    // The seated snapshot ends with the sight offsets and one mechanic flag.
    bowYaw: b.readFloatLE(n - 9),
    bowPitch: b.readFloatLE(n - 5),
    coax: b[coax],
    alive: b[commander],
    hatch: b[commander + 1],
    hatchHeight: b.readFloatLE(commander + 2),
    mount: b[commander + 6],
    rounds: b[commander + 8],
    broken: (message.length - n - 3) / 2,
  }
}

test(
  'Windows co-op rooms and the download page work together in the standalone deployment bundle',
  { timeout: 55000 },
  async (t) => {
    const reserve = createServer().listen(0, '127.0.0.1')
    await once(reserve, 'listening')
    const port = reserve.address().port
    reserve.close()
    await once(reserve, 'close')
    const origin = 'https://tanks.sterkowitz.com'
    const base = 'ws://127.0.0.1:' + port
    const child = spawn(process.execPath, ['--max-old-space-size=192', 'dist/server.cjs'], {
      windowsHide: true,
      env: { ...process.env, NODE_ENV: 'production', PUBLIC_ORIGIN: origin, PORT: String(port) },
      stdio: ['ignore', 'pipe', 'inherit'],
    })
    const peers = new Set()
    t.after(async () => {
      for (const ws of peers) ws.terminate()
      if (child.exitCode === null) {
        const exit = once(child, 'exit')
        child.kill()
        await exit
      }
    })
    await once(child.stdout, 'data', { signal: AbortSignal.timeout(10000) })
    const health = await fetch('http://127.0.0.1:' + port + '/healthz').then((r) => r.json())
    assert.equal(health.platform, 'windows')
    assert.equal(health.windows, version)
    assert.equal(health.protocol, undefined)
    const native = { headers: { 'X-Forest-Patrol': 'windows' } }
    async function open() {
      const ws = new WebSocket(base + '/patrol', native)
      peers.add(ws)
      const queue = []
      ws.on('message', (b, binary) => {
        assert.ok(binary)
        queue.push(b)
      })
      ws.on('close', () => peers.delete(ws))
      await once(ws, 'open', { signal: AbortSignal.timeout(4000) })
      async function next(predicate = () => true, timeout = 4000) {
        const until = performance.now() + timeout
        while (performance.now() < until) {
          while (queue.length) {
            const message = queue.shift()
            if (predicate(message)) return message
          }
          if (ws.readyState === ws.CLOSED) throw Error('Unexpected disconnect')
          await delay(8)
        }
        throw Error('Timed out waiting for ' + predicate)
      }
      return {
        ws,
        next,
        send: (data) => ws.send(data),
        frame: async (match = () => true) =>
          state(await next((b) => (b[0] === 5 || b[0] === 6) && match(state(b)))),
        async leave() {
          const gone = once(ws, 'close')
          ws.send(Buffer.of(2))
          await gone
        },
      }
    }
    async function enter(code = '', forest = layout, steel = false) {
      const client = await open()
      client.send(hello(code, version, forest, steel))
      const welcome = await client.next()
      assert.equal(welcome[0], 1)
      assert.equal(welcome[1], version)
      client.code = welcome.toString('ascii', 2)
      assert.match(client.code, /^[A-HJ-NP-Z2-9]{8}$/)
      if (code) assert.equal(client.code, code)
      client.initial = await client.frame()
      return client
    }
    async function denied(message, reason) {
      const client = await open()
      const gone = once(client.ws, 'close')
      client.send(message)
      assert.deepEqual(await client.next(), Buffer.of(8, reason))
      await gone
    }

    await t.test('strict protocol, map, size, origin and invite checks', async () => {
      for (const [path, options] of [
        ['/patrol', { origin }],
        ['/ws', native],
        ['/ws', { origin }],
        ['/ws', { origin: 'https://other.invalid' }],
      ]) {
        const ws = new WebSocket(base + path, options)
        const [problem] = await once(ws, 'error')
        assert.match(problem.message, /403/)
      }
      await denied(hello('', version - 1), 1)
      await denied(hello('', version, 7), 1)
      await denied(hello('AAAAAAAA'), 2)
      await denied(Buffer.of(1, version), 7)
      for (const bad of ['hello', Buffer.alloc(37), Buffer.of(6, 1)]) {
        const c = await open()
        const gone = once(c.ws, 'close')
        c.send(bad)
        const [status] = await gone
        assert.ok(status === 1008 || status === 1009 || status === 1006)
      }
    })
    await t.test('the previous Windows road can host, but different maps cannot share a room', async () => {
      const previous = 2307142139
      const modern = await enter()
      const store = await enter('', previous)
      await denied(hello(store.code), 1)
      await denied(hello(modern.code, version, previous), 1)
      const guest = await enter(store.code, previous)
      await guest.leave()
      await store.leave()
      await modern.leave()
    })
    await t.test('Patrol accepts current and prior turret capabilities in either order', async () => {
      for (const modern of [false, true]) {
        const host = await enter('', layout, modern)
        const guest = await enter(host.code, layout, !modern)
        await guest.leave()
        await host.leave()
      }
    })
    await t.test(
      'private rooms, seat trades, role enforcement, stale inputs and leader transfer',
      async () => {
        const a = await enter(),
          b = await enter(a.code),
          c = await enter(a.code)
        await denied(hello(a.code), 3)
        const start = await a.frame((s) => s.seats[2] === 2)
        assert.deepEqual(start.seats, [0, 1, 2])
        assert.equal(start.hp, 130)
        assert.equal(start.rounds, 100)
        const v = start.revision
        b.send(command(v, 4))
        c.send(command(v, 3))
        b.send(command(v, 0, 0))
        const asked = await a.frame((s) => s.requests[1] === 0)
        assert.equal(asked.underway + asked.view, 0)
        a.send(command(v, 0, 1))
        const traded = await c.frame((s) => s.seats[0] === 1)
        assert.deepEqual(traded.seats, [1, 0, 2])
        assert.equal(traded.mission, 2)
        // Older clients can still send the former First Contact toggle.
        a.send(command(traded.revision, 2))
        const patrol = await a.frame((s) => s.serial > traded.serial + 1)
        assert.equal(patrol.mission, 2)
        assert.equal(patrol.revision, traded.revision)
        a.send(command(patrol.revision, 3))
        const over = await a.frame((s) => s.view === 1)
        a.send(command(over.revision, 4))
        const battle = await a.frame((s) => s.underway)
        const rev = battle.revision
        assert.equal(battle.enemies, 7)
        assert.equal(battle.view, 1)
        a.send(command(traded.revision, 5))
        a.send(command(rev, 10))
        c.send(command(rev, 6))
        c.send(motion(rev, 1, 1, true, 24, 0.19, 0.03))
        await delay(220)
        const safe = await a.frame((s) => s.serial > battle.serial + 8)
        assert.equal(safe.shots + safe.hatch + safe.distance, 0)
        assert.deepEqual([safe.bow, safe.coax], [150, 150])
        assert.deepEqual([safe.bowYaw, safe.bowPitch], [0, 0])
        assert.ok(Math.abs(safe.bearing) < 0.15)
        b.send(motion(rev, 1, 1, false, 8, -0.125, 0.0625))
        a.send(motion(rev, 0, 0.62, false, 16))
        a.send(command(rev, 6))
        await c.next((m) => m[0] === 7 && m[3] === 2)
        const moved = await c.frame((s) => s.distance > 0.037 && s.shots === 1 && s.bearing > 0.07)
        assert.ok(moved.loading > 0)
        assert.ok(moved.bow < 150 && moved.coax < 150)
        assert.deepEqual([moved.bowYaw, moved.bowPitch], [-0.125, 0.0625])
        assert.ok(moved.underway)
        const stopped = await b.frame((s) => s.distance > 0.08 && Math.abs(s.speed) < 0.0001)
        assert.ok(stopped.distance < 1)
        await a.leave()
        const promoted = await b.frame((s) => s.slot === 0)
        assert.deepEqual(promoted.seats, [0, -1, 2])
        assert.equal(promoted.underway, 1)
        const d = await enter(c.code)
        assert.equal(d.initial.slot, 1)
        assert.equal(d.initial.shots, 1)
        b.send(command(d.initial.revision, 5))
        const lobby = await d.frame((s) => !s.underway)
        assert.equal(lobby.shots + lobby.distance, 0)
        await d.leave()
        await b.leave()
        await c.leave()
        await denied(hello(a.code), 2)
      }
    )
    await t.test('mounted gun, rate of fire and disconnect cannot bypass dismount', async () => {
      const a = await enter(),
        b = await enter(a.code),
        c = await enter(a.code)
      a.send(command(c.initial.revision, 4))
      const rev = (await c.frame((s) => s.underway)).revision
      // Cover the exposed spotter by disabling the Panzer's turret.
      const cover = motion(rev, 0, 0.044)
      cover.writeFloatLE(-0.095, 16)
      b.send(cover)
      c.send(command(rev, 10))
      await c.frame((s) => s.hatchHeight >= 0.999)
      c.send(command(rev, 11))
      const mounting = await b.frame((s) => s.mount === 1)
      assert.equal(mounting.hatch, 1)
      b.send(cover)
      b.send(command(rev, 6))
      await c.frame((s) => s.mount === 2)
      c.send(motion(rev, 0, 0, true))
      const shot = await a.frame((s) => s.rounds < 100)
      assert.equal(shot.mount, 2)
      await c.leave()
      const leaving = await a.frame((s) => s.mount === 3 && s.seats[2] === -1)
      assert.equal(leaving.hatch, 1)
      assert.equal(leaving.shots, 1)
      await b.leave()
      await a.leave()
    })
    await t.test('room cap, downloads at capacity, invalid values and slot cleanup', async () => {
      const privateRooms = []
      for (let i = 0; i < 4; i++) privateRooms.push(await enter())
      assert.equal(new Set(privateRooms.map((c) => c.code)).size, 4)
      await denied(hello(), 4)
      const response = await fetch('http://127.0.0.1:' + port + '/')
      assert.equal(response.status, 200)
      assert.match(await response.text(), /Download for Windows/)
      const [a, ...rest] = privateRooms
      const finished = once(a.ws, 'close')
      a.send(motion(a.initial.revision, Number.NaN))
      assert.deepEqual(await a.next((m) => m[0] === 8), Buffer.of(8, 7))
      await finished
      for (const room of rest) await room.leave()
      await (await enter()).leave()
    })
  }
)
