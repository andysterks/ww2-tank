import test from 'node:test'
import assert from 'node:assert/strict'
import { Battle, unit } from '../src/sim.ts'
import { specs, dist } from '../src/data.ts'
import { Replica } from '../src/replica.ts'
import { Rooms, controls } from '../server/rooms.ts'
import { frame, terrain } from '../server/frames.ts'
const input = (parts = {}) => ({
  throttle: 0,
  steer: 0,
  fire: false,
  high: false,
  ammo: 'AP',
  target: { x: 0.1, z: 27 },
  ...parts,
})
const run = (g, seconds, ...orders) => {
  for (let n = 0; n < Math.ceil(seconds * 60); n++) g.stepTeam(1 / 60, orders)
}
const fixture = () => {
  const g = new Battle('jumbo', false, ['stuart'])
  g.props.cells.clear()
  g.enemies = [unit('pak', 4, 31, Math.PI)]
  g.players[0].x = -40
  g.scan()
  return g
}
const peer = () => ({
  messages: [],
  closed: false,
  send(s) {
    this.messages.push(JSON.parse(s))
  },
  close() {
    this.closed = true
  },
  last(type) {
    return this.messages.findLast((m) => m.type === type)
  },
})
test('team formation clears trees and each hull, with two extra threats per wingman', () => {
  const g = new Battle('jumbo', false, ['jumbo', 'jumbo', 'jumbo'])
  assert.equal(g.enemies.length, 14)
  for (const p of [...g.players, ...g.enemies.slice(8)]) {
    assert.ok(g.props.near(p).every((o) => dist(p, o) > p.radius * 0.78 + o.radius))
    assert.ok(g.players.every((q) => p === q || dist(p, q) > p.radius + q.radius))
  }
  run(g, 2, input(), input(), input(), input())
  assert.equal(g.status, 'ready')
  run(g, 0.6, input(), input({ throttle: 1 }), input(), input({ steer: 1 }))
  assert.equal(g.players[0].speed, 0)
  assert.ok(g.players[1].speed > 0)
  assert.ok(g.players[3].yaw > 0)
})
test('a second commander can spot, fire and score independently, no friendly fire', () => {
  const g = fixture(),
    [first, second] = g.players
  assert.ok(g.enemies[0].spotted)
  run(g, 0.5, input(), input({ target: g.enemies[0], fire: true, ammo: 'HE' }))
  assert.equal(g.status, 'victory')
  assert.equal(g.kills, 1)
  assert.equal(first.fired, 0)
  assert.equal(second.fired, 1)
  assert.ok(second.reload > 2)
  assert.ok(g.craters.length)
  const h = fixture()
  h.players[0].x = 4
  h.players[0].z = 38
  run(h, 0.5, input(), input({ target: h.enemies[0], fire: true }))
  assert.equal(h.players[0].hp, specs.jumbo.hp)
  assert.equal(h.kills, 1)
})
test('AI engages the exposed wingman, who can return if the lead survives', () => {
  const g = fixture(),
    [first, second] = g.players
  run(g, 5, input(), input({ steer: 0.00001 }))
  assert.equal(g.enemies[0].targetSlot, 1)
  assert.equal(first.hp, specs.jumbo.hp)
  assert.equal(second.hp, 0)
  assert.ok(second.respawn > 9)
  assert.equal(g.status, 'playing')
  assert.ok(g.props.items.some((o) => o.kind === 'wreck' && !o.broken))
  g.enemies[0].z = -50
  run(g, 12, input(), input())
  assert.equal(second.hp, specs.stuart.hp)
  assert.equal(second.respawn, 0)
  assert.equal(
    g.props.items.some((o) => o.kind === 'wreck' && !o.broken),
    false
  )
  assert.equal(g.focus, first)
})
test('crew damage and repairs stay local and a simultaneous knockout ends the match', () => {
  const g = fixture()
  g.status = 'playing'
  const [a, b] = g.players
  const e = g.enemies[0]
  const hit = (p) => g.damage(p, { ...input(), x: p.x, z: p.z, yaw: 0, owner: e, traveled: 4 })
  b.hp = 120
  hit(b)
  assert.equal(b.hp, 16)
  assert.ok(b.repair)
  assert.equal(a.repair, 0)
  hit(b)
  assert.equal(b.hp, 0)
  a.hp = 1
  hit(a)
  assert.equal(g.status, 'defeat')
  run(g, 14, input(), input())
  assert.equal(g.players[1].hp, 0)
})
test('a client receives shared cover and wrecks without hidden contacts, private damage or a new local unit each tick', () => {
  const host = new Battle('sherman', false, ['jumbo'])
  const replica = new Replica(
    {
      members: [
        { id: 1, tank: 'sherman' },
        { id: 3, tank: 'jumbo' },
      ],
      winter: false,
      tactical: true,
    },
    3
  )
  const g = replica.game,
    p = g.player
  assert.equal(p.model, 'jumbo')
  run(host, 0.55, input({ fire: true }), input())
  const first = frame(host)
  assert.equal(first.enemies.at(-1), null)
  first.effects.push({ x: 0, z: 0, type: 'hurt', slot: 0 })
  replica.terrain(structuredClone(terrain(host)))
  replica.frame(structuredClone(first))
  assert.equal(g.kills, 1)
  assert.equal(g.fired, 0)
  assert.equal(g.players[0].fired, 1)
  assert.equal(
    g.effects.some((e) => e.type === 'hurt'),
    false
  )
  assert.ok(g.effects.some((e) => e.type === 'fire' && e.remote))
  const length = g.props.items.length
  const i = host.props.items.findIndex((o) => o.kind === 'pine')
  host.props.items[i].broken = true
  replica.terrain(structuredClone(terrain(host)))
  assert.ok(g.props.items[i].broken)
  assert.equal(length, g.props.items.length)
  run(host, 0.2, input(), input({ throttle: 1 }))
  replica.frame(frame(host))
  replica.update(0.04)
  assert.equal(g.player, p)
  assert.ok(p.speed > 0 && p.z < 43)
  assert.equal(g.enemies[0].hp, 0)
})
test('invalid input is discarded and untrusted state is never copied into a tank', () => {
  for (const bad of [
    null,
    0,
    {},
    input({ steer: NaN }),
    input({ throttle: Infinity }),
    input({ ammo: 'nuke' }),
    input({ target: { x: 1, z: 900 } }),
    input({ drive: { strength: 2 } }),
  ])
    assert.equal(controls(bad), undefined)
  assert.deepEqual(
    controls(input({ hp: 9999, slot: 3, target: { x: 0.1, z: 27, model: 'tiger' } })),
    input()
  )
})
test('private rooms enforce capacity, host settings, transfer, expiring reconnect and replay', () => {
  const service = new Rooms(),
    host = peer(),
    guest = peer(),
    others = [peer(), peer()]
  service.handle(host, { type: 'create', tank: 'sherman', name: '<Able>' }, 0)
  const { code, token } = host.last('welcome')
  const join = { type: 'join', code, tank: 'stuart' }
  const alone = peer()
  service.handle(alone, { ...join, code: 'bad' }, 0)
  assert.ok(alone.last('error').fatal)
  service.handle(host, { type: 'start' }, 0)
  assert.ok(host.last('error'))
  for (const p of [guest, ...others]) service.handle(p, join, 10)
  const fifth = peer()
  service.handle(fifth, join, 20)
  assert.match(fifth.last('error').message, /four/)
  service.handle(guest, { type: 'start' }, 30)
  assert.equal(guest.last('room').room.inBattle, false)
  service.handle(host, { type: 'conditions', winter: true, tactical: false }, 40)
  service.handle(guest, { type: 'select', tank: 'jumbo' }, 50)
  assert.equal(host.last('room').room.members[1].tank, 'jumbo')
  assert.equal(host.last('room').room.members[0].name, 'Able')
  assert.equal(guest.last('room').room.winter, true)
  assert.equal(guest.last('room').room.tactical, false)
  assert.ok(!JSON.stringify(guest.messages).includes(token))
  service.handle(host, { type: 'start' }, 60)
  assert.ok(guest.last('room').room.inBattle)
  const late = peer()
  service.handle(late, join, 65)
  assert.match(late.last('error').message, /started/)
  service.handle(guest, { type: 'input', input: input({ throttle: 1 }) }, 70)
  for (let t = 80; t < 420; t += 33) service.tick(t)
  assert.ok(host.last('frame').allies[1].speed > 0)
  service.tick(700)
  service.tick(740)
  assert.equal(host.last('frame').allies[1].speed, 0)
  service.disconnect(host, 800)
  assert.equal(guest.last('room').room.host, 1)
  const bad = peer()
  service.handle(bad, { type: 'resume', code, token: 'wrong' }, 801)
  assert.ok(bad.last('error'))
  const again = peer()
  service.handle(again, { type: 'resume', code, token }, 900)
  assert.equal(again.last('welcome').id, 0)
  assert.ok(again.last('frame') && again.last('terrain'))
  assert.equal(again.last('room').room.host, 1)
  service.disconnect(again, 1000)
  service.tick(47_000)
  assert.ok(guest.last('room').room.members[0].left)
  for (const p of others) service.disconnect(p, 47_001, true)
  guest.seat.room.battle.status = 'victory'
  service.tick(47_100)
  service.handle(guest, { type: 'lobby' }, 47_300)
  assert.equal(guest.last('room').room.inBattle, false)
  assert.equal(guest.last('room').room.members.length, 1)
  service.disconnect(guest, 47_500, true)
  assert.equal(service.size, 0)
})
