import test from 'node:test'
import assert from 'node:assert/strict'
import { Battle, armor, unit } from '../src/sim.ts'
import { bounds, roster, specs, spawn } from '../src/data.ts'
import { patrol } from './patrol.mjs'

const idle = { throttle: 0, steer: 0, fire: false, high: false, target: { x: 0, z: 5 } }
function run(g, seconds, control = {}) {
  for (let n = 0; n < Math.ceil(seconds * 60); n++) g.step(1 / 60, { ...idle, ...control })
}
function fixture(type = 'sherman', enemy = 'luchs') {
  const g = new Battle(type)
  g.enemies = [unit(enemy, 0, 31, Math.PI)]
  g.props.cells.clear()
  g.scan()
  return g
}
function plant(g, kind, x, z) {
  const o = { kind, x, z, radius: 1, scale: 1, broken: false, yaw: 0, variant: 0 }
  const key = Math.floor(x / 8) * 100 + Math.floor(z / 8)
  g.props.cells.set(key, [...(g.props.cells.get(key) ?? []), o])
  return o
}
test('the mission stays safe while choosing a vehicle or aiming', () => {
  const g = new Battle()
  run(g, 40, { target: g.enemies[0] })
  assert.equal(g.status, 'ready')
  assert.equal(g.fired, 0)
  assert.equal(g.elapsed, 0)
  assert.equal(g.enemies[0].spotted, true)
  assert.equal(g.enemies.at(-1).spotted, false)
  assert.deepEqual(
    new Set(spawn.map(([id]) => id)),
    new Set(['luchs', 'panzer', 'panther', 'tiger', 'squad', 'pak'])
  )
})
test('a single well-aimed starting shot knocks out the Luchs', () => {
  const g = new Battle()
  run(g, 0.5, { fire: true, target: g.enemies[0] })
  assert.equal(g.kills, 1)
  assert.equal(g.fired, 1)
  assert.equal(g.enemies[0].hp, 0)
  assert.equal(g.status, 'playing')
})
test('front slope, side and rear thickness and independently rotated turret', () => {
  for (const type of roster) {
    const t = unit(type, 0, 0, 0),
      s = specs[type]
    assert.ok(armor(t, Math.PI).effective > s.hull[0])
    assert.equal(armor(t, -Math.PI / 2).effective, s.hull[1])
    assert.equal(armor(t, 0).face, 2)
    t.gun = Math.PI
    assert.equal(armor(t, 0, true).effective, s.turret[0] / Math.cos((s.turretSlope[0] * Math.PI) / 180))
  }
  const p = unit('panther', 0, 0, 0)
  assert.ok(armor(p, Math.PI).effective > 135)
  assert.ok(armor(p, Math.PI / 2).effective < 60)
})
test('88 mm can destroy the Stuart in a single hit, Jumbo survives', () => {
  for (const type of roster) {
    const g = fixture(type, 'pak')
    g.status = 'playing'
    g.shoot(g.enemies[0], 'AP', 36)
    run(g, 0.5)
    assert.equal(g.status, type === 'stuart' ? 'defeat' : 'playing')
    assert.equal(g.player.hp, Math.max(0, specs[type].hp - specs.pak.power))
  }
})
test('angled frontal armor can stop a shell that penetrates the side', () => {
  const g = fixture('jumbo', 'panzer')
  g.status = 'playing'
  g.shoot(g.enemies[0], 'AP', 30)
  run(g, 0.5)
  assert.equal(g.player.hp, specs.jumbo.hp)
  g.player.yaw = Math.PI / 2
  g.shoot(g.enemies[0], 'AP', 30)
  run(g, 0.5)
  assert.equal(g.player.hp, specs.jumbo.hp - specs.panzer.power)
})
for (const kind of ['pine', 'oak', 'bush'])
  test(kind + ' intercepts outgoing and incoming rounds', () => {
    const g = fixture('stuart', 'pak'),
      o = plant(g, kind, 0, 36)
    run(g, 0.5, { fire: true, target: g.enemies[0] })
    assert.equal(o.broken, true)
    assert.equal(g.enemies[0].hp, specs.pak.hp)
    assert.ok(g.effects.some((e) => e.type === 'impact' && e.z === 37))
    o.broken = false
    g.shoot(g.enemies[0], 'AP', 36)
    run(g, 0.5)
    assert.equal(o.broken, true)
    assert.equal(g.player.hp, specs.stuart.hp)
  })
test('HE detonates at cover, clears nearby foliage and damages infantry by blast', () => {
  const g = fixture('sherman', 'squad')
  g.ammo = 'HE'
  const a = plant(g, 'bush', 0, 34),
    b = plant(g, 'pine', 2, 35),
    rock = plant(g, 'rock', -2, 35)
  run(g, 0.5, { fire: true, target: g.enemies[0] })
  assert.ok(a.broken && b.broken && !rock.broken)
  assert.equal(g.kills, 1)
  assert.equal(g.status, 'victory')
  assert.ok(g.effects.some((e) => e.type === 'blast' && e.z === 35))
})
test('bushes can be crushed, rocks block driving and survive shells', () => {
  const g = fixture()
  const bush = plant(g, 'bush', 0, 40),
    rock = plant(g, 'rock', 0, 36)
  run(g, 2, { throttle: 1, fire: true })
  assert.ok(bush.broken && !rock.broken)
  assert.ok(g.player.z < 40 && g.player.z > 37)
  assert.equal(g.kills, 0)
})
test('warning before the first shot and a repair delay after taking damage', () => {
  const g = fixture('sherman', 'pak')
  run(g, 4, { steer: 0.01 })
  assert.ok(g.enemies[0].warning > 0 && g.shots.length === 0)
  run(g, 3.5)
  assert.ok(g.player.hp < specs.sherman.hp)
  const hp = g.player.hp
  g.enemies[0].z = -55
  run(g, 16)
  assert.equal(g.player.hp, hp)
  run(g, 4)
  assert.ok(g.player.hp > hp && g.player.hp <= hp + 4)
})
test('reverse, turning, and map limits', () => {
  const g = fixture()
  run(g, 13, { throttle: -1 })
  assert.equal(g.player.z, bounds)
  run(g, 1.2, { steer: -1 })
  assert.ok(g.player.yaw < -0.5)
})
for (const model of roster)
  test(model + ' can clear all eight encounters using regular controls', () => {
    const game = patrol(model)
    assert.equal(game.status, 'victory')
    assert.equal(game.kills, spawn.length)
    assert.ok(game.player.hp > 0)
    assert.ok(game.enemies.every((e) => e.hp === 0))
  })
