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
  reload: 14,
  equip: 15,
  crouch: 16,
  fire: 17,
  jump: 18,
  dismount: 19,
  salvage: 20,
}
function command(rev, action, n = 0) {
  const msg = Buffer.alloc(16)
  msg[0] = 4
  msg.writeUInt16LE(rev, 1)
  msg[3] = action
  msg.writeFloatLE(n, 4)
  return msg
}
function motion(rev, type, forward = 0, yaw = 0) {
  const m = Buffer.alloc(type === 3 ? 36 : 28)
  m[0] = type
  m.writeUInt16LE(rev, 1)
  m.writeFloatLE(forward, 4)
  if (type === 9) m.writeFloatLE(yaw, 12)
  return m
}
function read(packet, version) {
  const size = packet.readUInt16LE(1)
  assert.ok(size > 400 && size <= 2560 && size + 3 <= packet.length)
  const b = packet.subarray(3, 3 + size)
  assert.equal(b[0], version)
  let offset = 19
  const people = Array.from({ length: 6 }, () => {
    const role = b[offset] - 1,
      dead = b[offset + 1],
      seat = b[offset + 2] - 1,
      next = b[offset + 3] - 1
    const reached = b[offset + 4]
    const transfer = next < 0 ? 0 : b.readFloatLE(offset + 5)
    offset += next < 0 ? 5 : 9
    return { role, dead, seat, next, reached, transfer }
  })
  const feet = Array.from({ length: 6 }, () => {
    const f = {
      stance: b[offset],
      kit: b[offset + 1],
      task: b[offset + 2],
      support: b[offset + 3],
      gun: b[offset + 4] - 1,
      rockets: b[offset + 6],
      rounds: b[offset + 7],
      loaded: b[offset + 9],
      remaining: b.readFloatLE(offset + 11),
      travel: b.readFloatLE(offset + 31),
      yaw: b.readFloatLE(offset + 35),
    }
    offset += 63 + (f.task === 3 ? 12 : 0)
    return f
  })
  for (let i = 0; i < 3; i++) offset += b[offset] ? 17 : 1
  for (const f of feet.slice(0, 3)) {
    f.specialty = b[offset]
    f.radio = b.readFloatLE(offset + 1)
    offset += 5
  }
  const dropped = b[offset]
  offset += dropped ? 14 : 1
  const markedAt = b.readUInt16LE(offset) - 600
  offset += markedAt >= 0 && b.readUInt16LE(15) - markedAt < 600 ? 14 : 2
  const called = b.readUInt16LE(offset) - 1
  offset += called < 0 ? 2 : 18
  const smoke = []
  if (version >= 5) {
    // v5 appends three handling values per player and up to three
    // dated launch positions. The same position goes to both sides.
    for (const f of feet) {
      f.steady = b.readFloatLE(offset)
      f.exertion = b.readFloatLE(offset + 4)
      f.strain = b.readFloatLE(offset + 8)
      offset += 12
    }
    for (let i = 0; i < 3; i++) {
      const fired = b.readUInt16LE(offset) - 1
      offset += 2
      if (fired >= 0) {
        smoke.push([fired, ...[0, 4, 8, 12].map((n) => b.readFloatLE(offset + n))])
        offset += 16
      }
    }
  }
  return {
    smoke,
    dropped,
    markedAt,
    called,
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
    tankX: b.readFloatLE(offset),
    distance: b.readFloatLE(offset + 24),
    shots: b.readUInt16LE(offset + 93),
  }
}
test('one life Ambush over real private rooms', { timeout: 94000 }, async (t) => {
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
  assert.equal(health.ambush, 6)
  const open = async (
    code = '',
    legacy = false,
    reject = 0,
    layout = 4036440004,
    version = 6,
    steel = true
  ) => {
    const creator = version === 6 ? 43 : version === 5 ? 41 : 39
    const socket = new WebSocket('ws://127.0.0.1:' + port + '/patrol', {
      headers: { 'X-Forest-Patrol': 'windows' },
    })
    sockets.add(socket)
    const user = { socket, code: '', error: 0, events: [], airBursts: [], latest: null }
    socket.on('message', (b) => {
      if (b[0] === 8) user.error = b[1]
      if (b[0] === 1) {
        assert.equal(b[10], creator)
        user.code = b.subarray(2, 10).toString()
      }
      if (b[0] === 7) {
        user.events.push(b[3])
        // A bomb is a Blast from MaxEnemies, distinct from a gun or rocket.
        if (b[3] === 3 && b.readInt32LE(4) === 8 && b.readInt32LE(8) === 7)
          user.airBursts.push({ before: user.latest.tick })
      }
      if (b[0] === 5 || b[0] === 6) {
        user.latest = read(b, version)
        const burst = user.airBursts.at(-1)
        if (burst && burst.after === undefined) burst.after = user.latest.tick
      }
    })
    socket.on('close', () => sockets.delete(socket))
    await once(socket, 'open')
    const hello = Buffer.alloc(legacy ? 6 : 7)
    hello[0] = 1
    hello[1] = health.windows
    hello.writeUInt32LE(layout, 2)
    if (!legacy) hello[6] = creator - Number(Boolean(code)) + (steel && version === 6 ? 2 : 0)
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
  const previous = 2307142139
  const older = await open('', false, 0, previous, 4)
  await open(older.code, false, 1)
  const friend = await open(older.code, false, 0, previous, 4)
  await friend.quit()
  await older.quit()
  const oldBuild = await open('', false, 0, undefined, 4)
  const companion = await open(oldBuild.code, false, 0, undefined, 4)
  await open(oldBuild.code, false, 1)
  await companion.quit()
  await oldBuild.quit()
  const timber = await open('', false, 0, undefined, 5)
  const partner = await open(timber.code, false, 0, undefined, 5)
  await open(timber.code, false, 1)
  await open(timber.code, false, 1, undefined, 4)
  await partner.quit()
  await timber.quit()
  // Turret-aware clients use 44/45 and retain the 43 reply. Older
  // clients must be able to host or join without seeing the extension.
  for (const modern of [false, true]) {
    const host = await open('', false, 0, undefined, 6, modern)
    const guest = await open(host.code, false, 0, undefined, 6, !modern)
    await guest.quit()
    await host.quit()
  }
  const a = await open()
  await open(a.code, false, 1, undefined, 5)
  await open(a.code, false, 1, undefined, 4)
  await open(a.code, false, 1, previous)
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
  await b.wait((s) => s.active && s.ready > 4300)
  assert.equal(b.latest.tankX, -512)
  assert.equal(a.latest.tankX, -26)
  assert.deepEqual(
    b.latest.feet.slice(0, 3).map((f) => f.specialty),
    [0, 1, 2]
  )
  assert.deepEqual(
    b.latest.feet.slice(0, 3).map((f) => f.rockets),
    [3, 0, 0]
  )
  assert.deepEqual(
    b.latest.feet.slice(0, 3).map((f) => f.kit),
    [0, 1, 5]
  )
  assert.equal(b.latest.called, -1)
  b.socket.send(motion(b.latest.rev, 9, 1))
  b.act('use')
  await delay(275)
  assert.equal(b.latest.feet[0].travel, 0)
  assert.equal(b.latest.feet[0].task, 0)
  await b.wait((s) => s.ready > 0 && s.ready <= 1500, 33500)
  a.socket.send(motion(a.latest.rev, 3, 1))
  a.act('dismount')
  // The second defender starts beside a randomly oriented Pak. Back away
  // along their actual facing so the carriage cannot block the test step.
  const deployed = await d.wait((s) => s.ready > 0 && s.ready <= 1500)
  d.socket.send(motion(deployed.rev, 9, -1, deployed.feet[1].yaw))
  d.act('equip', 6)
  d.act('salvage')
  e.act('equip', 6)
  b.act('use')
  await b.wait((s) => s.feet[0].gun === 0)
  await e.wait((s) => s.feet[2].kit === 6 && !s.feet[2].task)
  assert.equal(d.latest.feet[1].kit, 1)
  assert.equal(d.latest.feet[1].rockets, 0)
  let scoutYaw = deployed.feet[2].yaw
  const call = () => {
    const look = motion(e.latest.rev, 9, 0, scoutYaw)
    look[3] = 16
    look.writeFloatLE(-0.065, 16)
    e.socket.send(look)
  }
  call()
  await b.wait((s) => s.feet[1].travel > 0.15 && s.ready > 0)
  b.act('fire')
  await delay(200)
  assert.equal(a.latest.tick, 0)
  assert.equal(a.latest.people[0].next, -1)
  assert.equal(a.latest.distance, 0)
  assert.equal(a.latest.feet[0].gun, -1)
  assert.ok(b.latest.feet[1].travel > 0)
  assert.equal(b.latest.tankX, -512)
  assert.equal(e.latest.feet[2].radio, 0)
  assert.ok(!g.events.includes(8))
  await b.wait((s) => s.active && !s.ready, 17000)
  assert.ok(b.latest.tick < 40)
  assert.equal(b.latest.tankX, -26)
  b.act('shoot')
  b.socket.send(motion(b.latest.rev, 3, 1))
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
  // The crew only receives the warning after a completed call. The scout's
  // spotting pin and partial radio progress belong to the defenders.
  // The randomized scout spawn can face a tree inside the 11 m minimum.
  // Sweep across the road until the server accepts a sight line, then
  // keep that bearing for the rest of the transmission.
  for (const offset of [0, -0.25, 0.25, -0.5, 0.5, -0.85, 0.85, -1.2, 1.2]) {
    const angle = deployed.feet[2].yaw + offset
    scoutYaw = Math.atan2(Math.sin(angle), Math.cos(angle))
    const sent = e.latest.tick
    call()
    const sample = await e.wait((s) => s.feet[2].radio > 0 || s.tick >= sent + 9)
    if (sample.feet[2].radio > 0) break
  }
  assert.ok(e.latest.feet[2].radio > 0, 'scout found ground beyond the minimum call distance')
  e.act('fire')
  const spotted = await d.wait((s) => s.markedAt >= 0 && s.feet[2].radio > 0)
  const privateView = await a.wait((s) => s.tick >= spotted.tick)
  assert.equal(privateView.feet[2].radio, 0)
  assert.ok(privateView.markedAt < 0)
  assert.equal(privateView.called, -1)
  for (let i = 0; i < 15 && e.latest.called < 0; i++) {
    call()
    await delay(105)
  }
  const warning = await a.wait((s) => s.called >= 0)
  // The call commits after a 115-tick hold. The full delay from key down
  // to impact is 2,200 ticks, including the radio transmission.
  const impactTick = warning.called + 2085
  assert.ok(warning.called > spotted.tick && warning.tick < impactTick)
  c.act('transfer', 1)
  await delay(230)
  assert.equal(c.latest.people[4].next, -1)
  await open(a.code, false, 8)
  await a.wait((s) => s.people[0].seat === 1 && !s.bodies, 6200)
  a.act('dismount')
  await c.wait((s) => s.people[0].seat === -1)
  assert.equal(a.latest.feet[3].kit, 3)
  assert.equal(a.latest.feet[5].kit, 4)
  await a.wait((s) => s.people[0].seat === -1)
  await delay(335)
  a.act('fire')
  await b.wait((s) => s.feet[3].rounds === 6)
  // Leaving the gunner station puts the player on the rotating turret.
  // Walk left across the deck, step off and come to rest before jumping.
  const roof = await a.wait((s) => s.feet[3].support === 3)
  const outward = roof.feet[3].yaw - Math.PI / 2
  for (let n = 0; n < 12 && a.latest.feet[3].support >= 2; n++) {
    a.socket.send(motion(a.latest.rev, 9, 1, outward))
    await delay(80)
  }
  a.socket.send(motion(a.latest.rev, 9, 0, outward))
  await b.wait((s) => s.feet[3].support === 1)
  await a.wait((s) => s.feet[3].support === 0)
  a.act('crouch', 0)
  await a.wait((s) => s.feet[3].stance === 0)
  a.act('jump')
  await a.wait((s) => s.feet[3].support === 1)
  await a.wait((s) => s.feet[3].support === 0)
  a.act('transfer', 0)
  await a.wait((s) => s.people[0].seat === 0)
  assert.equal(a.latest.feet[3].rounds, 6)
  // Leave the field gun, shoulder the launcher and fire up and away
  // from the crew. Validate a fresh plume through the packed authority,
  // including the extended timer and the shared launch position.
  b.act('use')
  const unmounted = await b.wait((s) => s.feet[0].gun < 0 && !s.feet[0].task)
  const hold = motion(unmounted.rev, 9, 0, 1.52)
  hold[3] = 2 | 8
  hold.writeFloatLE(1.18, 16)
  for (let i = 0; i < 7; i++) {
    b.socket.send(hold)
    await delay(130)
  }
  const trained = await b.wait((s) => s.feet[0].steady > 0.8)
  assert.ok(trained.feet[0].strain > 0 && trained.feet[0].exertion > 0)
  b.act('fire')
  const fired = await b.wait((s) => s.smoke.length === 1)
  b.act('reload')
  const reload = await b.wait((s) => s.feet[0].task === 2)
  assert.ok(reload.feet[0].remaining > 5.5 && reload.feet[0].remaining <= 6)
  assert.equal(reload.feet[0].rockets, 2)
  const plume = await a.wait((s) => s.smoke.length === 1)
  assert.deepEqual(plume.smoke, fired.smoke)
  assert.ok(plume.smoke[0][0] <= fired.tick)
  const loaded = await a.wait((s) => s.feet[0].loaded === 1, 7000)
  assert.ok(Math.abs(loaded.tick - reload.tick - reload.feet[0].remaining * 100) <= 15)
  assert.deepEqual(loaded.smoke, fired.smoke)
  // The server sends effects between snapshots. Verify that the first
  // snapshot after the explosion brackets the same impact on both teams.
  for (const client of [a, e]) {
    await client.wait((s) => s.tick >= impactTick, 24000)
    assert.equal(client.airBursts.length, 1)
    const [burst] = client.airBursts
    assert.ok(burst.before < impactTick && burst.after >= impactTick)
  }
  assert.equal(b.latest.called, warning.called)
  await a.wait((s) => s.tick >= fired.smoke[0][0] + 1200, 4500)
  assert.deepEqual(a.latest.smoke, [])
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
  assert.equal(b.latest.called, -1)
  await d.quit()
  await e.quit()
  const fresh = await open(b.code)
  assert.equal(fresh.latest.host, 1)
  assert.equal(fresh.latest.people[0].role, 0)
  await fresh.quit()
  await b.quit()
  await open(a.code, false, 2)
})
