import { test } from 'node:test'
import assert from 'node:assert/strict'
import { Battle, unit } from '../src/sim.ts'
import { roster, specs } from '../src/data.ts'
import { frame } from '../server/frames.ts'
import { Replica } from '../src/replica.ts'

const idle = { throttle: 0, steer: 0, fire: false, target: { x: 0, z: 28 }, high: false }
function field(model = 'sherman', wing = []) {
  const g = new Battle(model, false, wing)
  g.props.cells.clear()
  g.enemies = [unit('panzer', -50, -50, 0)]
  g.status = 'playing'
  return g
}
function run(g, secs, ...orders) {
  for (let t = 0; t < Math.round(secs * 60); t++) g.stepTeam(1 / 60, orders)
}
function impact(g, p, lateral = 0.85, high = false, yaw = Math.PI) {
  const owner = g.enemies[0]
  g.damage(p, {
    x: p.x + p.radius * lateral,
    z: p.z,
    ammo: 'AP',
    owner,
    yaw,
    high,
    traveled: 8,
    range: 36,
    slope: 0,
    y0: 1.78,
  })
}
function close(a, b) {
  assert.ok(Math.abs(a - b) < 0.002, 'Expected ' + b + ', got ' + a)
}
for (const model of roster) {
  test(model + ' needs a 20 second quiet stop, restores one HP per second and caps at 75%', () => {
    const g = field(model)
    const p = g.player
    p.hp = 20
    p.repair = 20
    run(g, 20, idle)
    close(p.hp, 20)
    run(g, 5, idle)
    close(p.hp, 25)
    run(g, 130, idle)
    close(p.hp, specs[model].hp * 0.75)
    p.hp = specs[model].hp * 0.9
    run(g, 30, idle)
    close(p.hp, specs[model].hp * 0.9)
  })
}
test('driving, pivoting, touch steering or firing interrupts repairs, turret aiming alone does not', () => {
  for (const action of [
    { throttle: 1 },
    { steer: 1 },
    { drive: { strength: 1, heading: 0, reverse: false, precision: true } },
    { fire: true },
  ]) {
    const g = field(),
      p = g.player
    p.hp = 57
    run(g, 1, { ...idle, ...action })
    close(p.repair, action.fire ? 19 + 1 / 60 : 20)
    close(p.hp, 57)
    run(g, 18)
    close(p.hp, 57)
    run(g, 3, { ...idle, target: { x: 17, z: 43 } })
    assert.ok(p.hp > 57 && p.hp <= 59.01)
    assert.ok(p.gun > 1)
  }
})
test('a fresh damaging hit resets work, while a deflection leaves the crew uninterrupted', () => {
  const g = field('jumbo'),
    p = g.player
  p.hp = 103
  p.repair = 3
  impact(g, p)
  assert.equal(p.repair, 3)
  assert.equal(p.hp, 103)
  p.yaw = Math.PI / 2
  impact(g, p)
  assert.equal(p.hp, 69)
  assert.equal(p.repair, 20)
  run(g, 19)
  close(p.hp, 69)
})
test('a damaged enemy never regenerates its hull, even when the component crew has finished', () => {
  const g = field(),
    foe = g.enemies[0]
  foe.hp = 37
  foe.faults.engine = 15
  run(g, 65)
  assert.equal(foe.hp, 37)
  assert.equal(foe.faults.engine, 0)
})
test('faults expire independently and a track returns to the correct side in co-op', () => {
  const g = field('sherman', ['sherman'])
  const [p, q] = g.players
  const replica = new Replica(
    {
      members: [
        { tank: 'sherman', id: 0 },
        { tank: 'sherman', id: 1 },
      ],
      winter: false,
      tactical: true,
    },
    1
  )
  impact(g, q, -0.91)
  assert.equal(q.faults.track, 7)
  assert.equal(q.trackSide, -1)
  q.faults.gun = 9
  q.faults.ring = 10
  q.faults.engine = 15
  q.faults.optics = 12
  run(g, 6)
  replica.frame(structuredClone(frame(g)))
  const local = replica.game.player
  assert.equal(p.repair, 0)
  assert.equal(local.trackSide, -1)
  close(local.faults.track, 1)
  close(local.repair, 14)
  run(g, 1.1)
  replica.frame(structuredClone(frame(g)))
  assert.equal(local.trackSide, 0)
  assert.equal(local.faults.track, 0)
  assert.ok(local.faults.gun > 1.8)
  run(g, 3)
  assert.equal(q.faults.gun, 0)
  assert.equal(q.faults.ring, 0)
  assert.ok(q.faults.engine > 4 && q.faults.optics > 1.8)
  run(g, 5)
  assert.equal(q.faults.engine, 0)
  assert.equal(q.faults.optics, 0)
  assert.ok(q.repair > 4)
  assert.equal(q.hp, 96)
})
