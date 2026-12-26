import { test } from 'node:test'
import assert from 'node:assert/strict'
import { Rooms } from '../server/rooms.ts'
import { Replica } from '../src/replica.ts'
import { Battle, unit } from '../src/sim.ts'
import { angle, delta, dist, offset, height, specs } from '../src/data.ts'
import {
  bearingToMark,
  boreHeight,
  designate,
  depression,
  elevationLimit,
  traceSight,
  traverse,
  sightRay,
} from '../src/crew.ts'
import { soldierPosition } from '../src/infantry.ts'
import { soft } from '../src/world.ts'
import { TouchDrive, driveAxes } from '../src/drive.ts'
import { path, westLoop } from './patrol.mjs'
const input = (extra = {}) => ({
  throttle: 0,
  steer: 0,
  target: { x: 0.1, z: 27 },
  high: false,
  ammo: 'AP',
  fire: false,
  lay: { bearing: 0, elevation: 0 },
  ...extra,
})

function crew(view = 'first', size = 3, begin = true) {
  const service = new Rooms()
  let now = 0
  const seat = () => ({
    inbox: new Map(),
    send(bytes) {
      const m = JSON.parse(bytes)
      this.inbox.set(m.type, m)
    },
    last(type) {
      return this.inbox.get(type)
    },
    close() {},
    tell(type, data = {}) {
      service.handle(this, { type, ...data }, now)
    },
    order(extra = {}, role = this.seat.info.role) {
      this.tell('input', { input: input(extra), role })
    },
  })
  const players = Array.from({ length: size }, seat),
    [a, b, c] = players
  a.tell('create', { tank: 'jumbo', crewView: view, tactical: false })
  const { code } = a.last('welcome')
  for (const s of players.slice(1)) s.tell('join', { code, tank: 'stuart' })
  const match = a.seat.room
  if (begin) a.tell('start')
  return {
    service,
    players,
    a,
    b,
    c,
    code,
    match,
    seat,
    get game() {
      return match.battle
    },
    step(seconds, tick) {
      for (let i = 0; i < Math.round(seconds * 30); i++) {
        if (tick) tick(i)
        now += 1000 / 30
        service.tick(now)
      }
    },
    skip(ms) {
      service.tick((now += ms))
    },
    drop(s) {
      service.disconnect(s, now)
    },
  }
}
test('crew room has three unique roles, host sets team view, one Sherman and eight hostiles', () => {
  const r = crew('first', 3, false)
  const { a, b, c, seat, code } = r
  const extra = seat()
  extra.tell('join', { code, tank: 'jumbo' })
  assert.match(extra.last('error').message, /three/)
  b.tell('select', { tank: 'stuart' })
  c.tell('perspective', { view: 'overhead' })
  assert.equal(r.match.crewView, 'first')
  a.tell('perspective', { view: 'overhead' })
  a.tell('start')
  assert.equal(r.game.players.length, 1)
  assert.equal(r.game.enemies.length, 8)
  assert.equal(r.game.player.model, 'sherman')
  for (const p of [a, b, c]) {
    const room = p.last('room').room
    assert.deepEqual(
      room.members.map((m) => m.role),
      ['driver', 'gunner', 'commander']
    )
    assert.ok(room.members.every((m) => m.tank === 'sherman'))
    assert.equal(room.crewView, 'overhead')
    const replica = new Replica(room, p.last('welcome').id)
    replica.frame(p.last('frame'))
    assert.equal(replica.slot, 0)
    assert.equal(replica.game.players.length, 1)
    assert.equal(replica.game.player, replica.game.focus)
  }
  a.tell('perspective', { view: 'first' })
  assert.equal(r.game.crew.view, 'overhead')
})
test('commands cannot cross stations and malformed inputs cannot move the tank or fire', () => {
  const { a, b, c, step, game: g } = crew()
  a.order({ fire: true, ammo: 'HE', lay: { bearing: 1, elevation: 0 } })
  b.order({ throttle: 1, steer: 1, drive: { heading: 0, reverse: false, strength: 1, precision: true } })
  c.order({ fire: true, throttle: 1 })
  c.order({ fire: true }, 'gunner')
  a.order({ fire: true }, 'gunner')
  b.order({ fire: true, lay: { bearing: Infinity, elevation: 0 } })
  b.order({ fire: true, lay: { bearing: 0, elevation: 20 } })
  b.order({ fire: true, lay: undefined })
  b.tell('mark', { aim: { bearing: 0, elevation: 0 } })
  a.tell('mark', { aim: { x: 1, z: 27 } })
  c.tell('mark', { aim: { bearing: NaN, elevation: 0 } })
  c.tell('mark', { aim: { x: 0.1, z: 27 } })
  step(1)
  assert.equal(g.crew.mark, undefined)
  assert.equal(g.status, 'ready')
  assert.equal(g.fired, 0)
  assert.equal(g.ammo, 'AP')
  assert.equal(g.player.z, 43)
  assert.equal(g.player.gun, 0)
})
for (const view of ['first', 'overhead'])
  test(view + ' crew can steer, engage and report one shared kill together', () => {
    const { a, b, c, game: g, step } = crew(view)
    a.order({ throttle: 1, fire: true })
    b.order({ fire: true, steer: 1 })
    step(0.4)
    assert.equal(g.fired, 1)
    assert.equal(g.kills, 1)
    assert.ok(g.player.z < 43)
    assert.equal(g.player.yaw, 0)
    for (const s of [b, c]) {
      assert.deepEqual(s.last('frame'), a.last('frame'))
      assert.equal(s.last('frame').allies.length, 1)
    }
    const p = g.player
    const v = p.speed
    a.tell('stop')
    b.order({ ammo: 'HE', lay: { bearing: 1.4, elevation: 0.1 }, target: { x: 10, z: 40 } })
    step(0.1)
    assert.ok(p.speed < v)
    assert.equal(a.last('frame').crew.ammo, 'HE')
    assert.ok(p.gun > 0)
    step(0.8)
    const stopped = p.gun
    assert.ok(stopped > 0.1 && stopped < 0.23)
    assert.equal(p.speed, 0)
    step(1)
    assert.equal(p.gun, stopped)
  })
test('station exchange requires both players and clears held controls immediately', () => {
  const { a, b, c, game: g, step, match, skip } = crew()
  b.order({ fire: true })
  a.order({ throttle: 1 })
  a.tell('station', { role: 'gunner' })
  assert.equal(a.seat.info.role, 'driver')
  assert.deepEqual(match.swap, { from: 0, to: 1 })
  c.tell('cancel-swap')
  assert.ok(match.swap)
  b.tell('station', { role: 'driver' })
  assert.equal(b.seat.info.role, 'driver')
  assert.equal(a.seat.info.role, 'gunner')
  assert.equal(match.swap, undefined)
  a.order({ throttle: 1 }, 'driver')
  b.order({ fire: true }, 'gunner')
  step(1)
  assert.equal(g.status, 'ready')
  c.tell('station', { role: 'gunner' })
  a.tell('cancel-swap')
  assert.equal(match.swap, undefined)
  c.tell('station', { role: 'gunner' })
  skip(21000)
  assert.equal(match.swap, undefined)
})
test('disconnect and release preserve the shared vehicle, host transfer, reconnect and replay', () => {
  const r = crew()
  const { a, b, c, code, match, seat, drop, step, skip } = r
  const token = a.last('welcome').token
  const hull = r.game.player
  a.order({ throttle: 1 })
  step(0.2)
  drop(a)
  c.tell('station', { role: 'driver' })
  assert.match(c.last('error').message, /reserved/)
  assert.equal(match.host, 1)
  step(0.5)
  assert.equal(hull.speed, 0)
  const back = seat()
  back.tell('resume', { code, token })
  assert.equal(back.seat.info.role, 'driver')
  assert.equal(back.last('frame').allies[0].hp, 130)
  back.tell('leave')
  assert.equal(r.game.player, hull)
  assert.ok(hull.hp && !hull.departed)
  c.tell('station', { role: 'driver' })
  assert.equal(c.seat.info.role, 'driver')
  drop(c)
  skip(46000)
  assert.ok(!hull.departed)
  b.tell('lobby')
  assert.equal(match.battle, undefined)
  assert.equal(match.seats.length, 1)
  b.tell('start')
  assert.equal(r.game.status, 'ready')
  assert.equal(match.round, 2)
  b.tell('leave')
  assert.equal(r.service.size, 0)
})
test('one player can practice every seat and a two-player crew can mark from the gunsight', () => {
  const solo = crew('first', 1)
  for (const role of ['gunner', 'commander', 'driver']) {
    solo.a.tell('station', { role })
    assert.equal(solo.a.seat.info.role, role)
  }
  const { b, game: g, step } = crew('first', 2)
  // The server uses the bore, even if the request claims a different heading.
  b.tell('mark', { aim: { bearing: 1, elevation: 0 } })
  assert.equal(g.crew.mark.model, 'luchs')
  step(0.1)
  b.tell('mark', { aim: null })
  assert.equal(g.crew.mark, undefined)
})
test('marks are last-known points, cannot reveal hidden enemies and expire even while learning the controls', () => {
  const { c, step, game: g } = crew()
  c.tell('mark', { aim: { bearing: 0, elevation: -0.08 } })
  const u = g.enemies[0],
    mark = g.crew.mark
  assert.equal(mark.model, 'luchs')
  u.x = 15
  u.spotted = false
  assert.equal(mark.x, 0.1)
  const hidden = designate(g, { bearing: angle(g.player, u), elevation: -0.06 })
  assert.equal(hidden?.model, undefined)
  step(12.2)
  assert.equal(g.status, 'ready')
  assert.equal(g.crew.mark, undefined)
  const o = crew('overhead')
  o.c.tell('mark', { aim: { x: 50, z: -54 } })
  assert.equal(o.game.crew.mark, undefined)
  o.c.tell('mark', { aim: { x: 0.1, z: 27 } })
  assert.equal(o.game.crew.mark.model, 'luchs')
  o.c.tell('mark', { aim: null })
  assert.equal(o.game.crew.mark, undefined)
})

function field(model = 'panzer', z = 29) {
  const g = new Battle('sherman', false, [], 'first')
  g.enemies = [unit(model, 0, z, Math.PI)]
  g.props.cells.clear()
  g.props.items = []
  g.scan()
  return g
}
function rayAt(g, u, aimHeight) {
  const p = g.player
  const pitch = Math.atan2(height(u.x, u.z) + aimHeight - height(p.x, p.z) - boreHeight, dist(u, p))
  return sightRay(p, angle(p, u), pitch)
}
test('turret traverse and elevation are limited, hull rotation carries the turret until corrected', () => {
  const g = field()
  const p = g.player
  for (let t = 0; t < 60; t++) g.step(1 / 60, input({ lay: { bearing: 2, elevation: 1 } }))
  assert.ok(Math.abs(p.gun - traverse) < 1e-6)
  assert.ok(Math.abs(g.crew.elevation - 0.25) < 0.001)
  for (let t = 0; t < 60; t++) g.step(1 / 60, input({ lay: { bearing: 2, elevation: 1 } }))
  assert.equal(g.crew.elevation, elevationLimit)
  const relative = delta(p.yaw, p.gun)
  for (let t = 0; t < 60; t++) g.step(1 / 60, input({ steer: 1, hold: true }))
  assert.ok(p.yaw > 0.4)
  assert.ok(Math.abs(delta(p.yaw, p.gun) - relative) < 0.0001)
  for (let t = 0; t < 240; t++) g.step(1 / 60, input({ lay: { bearing: 0, elevation: -1 } }))
  assert.equal(g.crew.elevation, depression)
})
test('an early trigger pull fires on the actual bore, ignoring the cursor and requested future angle', () => {
  const g = field()
  g.step(
    1 / 60,
    input({ fire: true, target: { x: 30, z: 43 }, high: true, lay: { bearing: 1.5, elevation: 0.4 } })
  )
  const s = g.shots[0]
  assert.ok(s.direct && s.yaw > 0 && s.yaw < 0.01 && s.slope < 0.01)
  for (let t = 0; t < 30; t++) g.step(1 / 60, input())
  assert.equal(g.hits, 1)
  assert.equal(g.fired, 1)
  assert.ok(g.enemies[0].hp < specs.panzer.hp)
})
test('optical ray distinguishes hull, turret, ground, overflight and solid cover', () => {
  const g = field(),
    u = g.enemies[0]
  const low = traceSight(g, rayAt(g, u, 1.17), 36)
  assert.equal(low.target, u)
  assert.ok(!low.high)
  const high = traceSight(g, rayAt(g, u, 2.29), 36)
  assert.equal(high.target, u)
  assert.ok(high.high)
  assert.equal(traceSight(g, rayAt(g, u, 7), 36).target, undefined)
  assert.equal(traceSight(g, rayAt(g, u, -2.25), 36).ground, true)
  const prop = { x: 0, z: 34, kind: 'wall', scale: 1, radius: 1, yaw: 0, variant: 0, broken: false }
  g.props.index(prop)
  assert.equal(traceSight(g, rayAt(g, u, 0.36), 36).obstacle, prop)
  assert.equal(traceSight(g, rayAt(g, u, 2.29), 36).target, u)
  prop.kind = 'pine'
  assert.equal(traceSight(g, rayAt(g, u, 2.29), 36).obstacle, prop)
  u.spotted = false
  assert.equal(traceSight(g, rayAt(g, u, 2), 36, true).target, undefined)
})
test('a first-person AP shot through a gap misses, while a single soldier can be hit', () => {
  const g = field('squad')
  const u = g.enemies[0]
  const gap = traceSight(g, rayAt(g, u, 1), 36)
  assert.equal(gap.target, undefined)
  for (const i of [0, 1]) {
    const body = soldierPosition(u, i)
    const hit = traceSight(g, rayAt(g, body, 1), 36)
    assert.equal(hit.target, u)
    assert.equal(hit.member, i)
  }
})
test('first-person HE hits foliage and takes out concealed troops in the blast', () => {
  const g = field('squad'),
    u = g.enemies[0]
  const tree = {
    ...offset(u, Math.PI, 2.6),
    kind: 'pine',
    scale: 1,
    radius: 1,
    yaw: 0,
    variant: 0,
    broken: false,
  }
  g.props.index(tree)
  u.spotted = false
  const shot = { ...rayAt(g, u, 1), direct: true, ammo: 'HE' }
  for (let t = 0; t < 50 && g.advance(shot, 1 / 60); t++);
  assert.ok(tree.broken)
  assert.equal(u.hp, 0)
  assert.equal(g.kills, 1)
})
test('a shared mark lets HE burst between soldiers without requiring a body hit', () => {
  const g = field('squad', 24)
  const u = g.enemies[0]
  const line = rayAt(g, u, 0.94)
  const mark = designate(g, { bearing: line.yaw, elevation: Math.atan(line.slope) }, true)
  assert.equal(mark.model, 'squad')
  const lay = bearingToMark(g.player, mark)
  const round = { ...sightRay(g.player, lay.bearing, lay.elevation), direct: true, ammo: 'HE' }
  for (let t = 0; t < 50 && g.advance(round, 1 / 60); t++);
  assert.ok(dist(round, u) < 2)
  assert.equal(g.kills, 1)
})
test('a shell flying out of sight does not explode or mark an arbitrary patch of ground', () => {
  const g = field()
  const sky = { bearing: 0, elevation: elevationLimit }
  assert.equal(designate(g, sky), undefined)
  const round = { ...sightRay(g.player, 0, elevationLimit), direct: true, ammo: 'HE' }
  for (let t = 0; t < 50 && g.advance(round, 1 / 60); t++);
  assert.ok(Math.abs(round.traveled - round.range) < 0.001)
  assert.equal(g.craters.length, 0)
  assert.equal(
    g.effects.some((e) => e.type === 'blast'),
    false
  )
  assert.equal(g.enemies[0].hp, specs.panzer.hp)
})
test('the entire crew sees one defeat and the host can change cameras for the next battle', () => {
  const r = crew()
  r.game.knockout(r.game.player)
  r.step(0.1)
  for (const s of r.players) {
    assert.equal(s.last('frame').status, 'defeat')
    assert.equal(s.last('frame').allies[0].hp, 0)
  }
  r.b.tell('lobby')
  assert.ok(r.game)
  r.a.tell('lobby')
  r.a.tell('perspective', { view: 'overhead' })
  r.a.tell('start')
  assert.equal(r.game.crew.view, 'overhead')
  assert.equal(r.game.status, 'ready')
  assert.equal(r.game.player.hp, specs.sherman.hp)
  assert.equal(r.match.round, 2)
})

// The driver follows roads with throttle and steering inputs. The gunner
// uses only spotted contacts and waits for the bore to reach the target.
for (const view of ['first', 'overhead'])
  for (const winter of [false, true])
    test(view + ' crew can clear a full Tactical ' + (winter ? 'winter' : 'autumn') + ' patrol', () => {
      const g = new Battle('sherman', winter, [], view)
      const p = g.player,
        drive = new TouchDrive(),
        dt = 1 / 60
      const road = winter && view === 'first' ? path : westLoop
      const rank = (u) => dist(u, p) - (u.model === 'pak' ? 27 : u.squad ? 12 : 0) - (u.warning ? 12 : 0)
      let next = 0,
        timeout = 13
      for (let i = 0; i < 60 * 200 && next < road.length * 3 && p.hp && g.status !== 'victory'; i++) {
        const q = road[next % road.length]
        if (dist(q, p) < 3.5 || g.elapsed > timeout || (!drive.route.length && !drive.go(g, q))) {
          next++
          drive.stop()
          timeout = g.elapsed + 13
          continue
        }
        const seen = g.enemies.filter((u) => u.hp && u.spotted).sort((a, b) => rank(a) - rank(b))
        const u = seen.find((u) => !g.cover(u, true)) ?? seen.find((u) => soft(g.cover(u)))
        const high = u && (u.model === 'panther' || u.model === 'panzer' || g.cover(u)?.kind === 'wall')
        const aim = u ?? q
        const he = u && (u.model === 'pak' || u.squad)
        const lay = bearingToMark(p, { ...aim, y: he ? 0.17 : high ? 2.31 : 1.25 })
        let fire = !!u && !p.reload
        if (view === 'first' && fire) {
          const hit = traceSight(g, sightRay(p, p.gun, g.crew.elevation), 36, true)
          fire =
            Math.abs(delta(p.gun, angle(p, u))) < 0.035 &&
            (hit.target === u ||
              (Math.abs(g.crew.elevation - lay.elevation) < 0.012 && !!(he || hit.obstacle)))
        }
        // First-person crews halt to trade fire. In overhead, pause for the
        // 88s on dry roads, maintaining momentum through the slower snow.
        const stop = u && (view === 'first' ? u.warning : !winter && u.model === 'pak')
        const order = stop ? undefined : drive.update(g, dt)
        const tracks = order ? driveAxes(p, order) : { throttle: 0, steer: 0 }
        g.step(dt, { target: aim, ...tracks, fire, ammo: he ? 'HE' : 'AP', lay, high })
        g.effects.length = 0
      }
      assert.equal(g.status, 'victory')
      assert.equal(g.kills, 8)
      assert.ok(g.player.hp > 0)
    })
