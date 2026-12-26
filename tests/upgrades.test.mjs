import test from 'node:test'
import assert from 'node:assert/strict'
import { patrol } from './patrol.mjs'
import { Battle, unit } from '../src/sim.ts'
import { dist, height, roster, specs, wetness, offset } from '../src/data.ts'
import { TouchDrive } from '../src/drive.ts'
import { visible, viewRange } from '../src/visibility.ts'
import { planManeuver } from '../src/tactics.ts'

const tick = 1 / 60
const idle = { throttle: 0, steer: 0, fire: false, high: false, target: { x: 0, z: 10 } }
function advance(g, seconds, input = {}) {
  for (let i = 0; i < Math.round(60 * seconds); i++) g.step(tick, { ...idle, ...input })
}
function duel(enemy = 'panzer', player = 'jumbo', z = 25) {
  const g = new Battle(player)
  g.status = 'playing'
  g.enemies = [unit(enemy, 0, z, Math.PI)]
  g.props.items = []
  g.props.cells.clear()
  g.scan()
  return g
}
function add(g, kind, x, z, radius = 1, scale = 1) {
  const o = { kind, x, z, radius, scale, broken: false, variant: 0, yaw: 0 }
  g.props.items.push(o)
  g.props.index(o)
  return o
}
function strike(g, u, { high = false, lateral = 0, ammo = 'AP', yaw = 0 } = {}) {
  const owner = u === g.player ? g.enemies[0] : g.player
  const pos = offset(u, yaw, -u.radius)
  const contact = offset(pos, yaw + Math.PI / 2, lateral * u.radius)
  g.damage(u, { ...contact, owner, yaw, high, ammo, traveled: 10, range: 36, y0: 1.7, slope: 0 })
}
for (const model of roster) {
  test(model + ' holds a full reload before firing again', () => {
    const g = duel('tiger', model, -30)
    const interval = { stuart: 2.6, sherman: 3.8, jumbo: 4.1 }[model]
    assert.equal(specs[model].reload, interval)
    advance(g, interval - 0.02, { fire: true })
    assert.equal(g.fired, 1)
    advance(g, 0.08, { fire: true })
    assert.equal(g.fired, 2)
  })
  test(model + ' tap-to-drive gets past the first burning wreck and crosses the bridge', () => {
    const g = new Battle(model),
      drive = new TouchDrive(),
      goal = { x: 1.5, z: 15.1 }
    advance(g, 0.5, { target: g.enemies[0], fire: true })
    assert.equal(g.kills, 1)
    assert.ok(drive.go(g, goal))
    assert.ok(drive.route.length > 1)
    for (let n = 0; n < 60 * 28; n++) {
      const order = drive.update(g, tick)
      if (!order) break
      g.step(tick, { ...idle, drive: order, target: goal })
    }
    assert.ok(dist(g.player, goal) < 0.4)
    assert.equal(g.player.speed, 0)
    assert.ok(g.props.items.some((o) => o.kind === 'wreck' && !o.broken))
  })
}

for (const [model, interval] of Object.entries({
  luchs: 2.65,
  panzer: 4,
  panther: 4.3,
  tiger: 5.2,
  pak: 5.6,
  squad: 5.4,
})) {
  test(model + ' gives a warning and aims during the reload', () => {
    const g = duel(model, 'jumbo', model === 'squad' ? 29 : 25)
    const u = g.enemies[0],
      fires = []
    let warning = 0
    for (let i = 0; i < 60 * 13 && fires.length < 2; i++) {
      // Observe two complete firing cycles on an unobstructed test range.
      g.step(tick, idle)
      if (u.warning) warning += tick
      if (g.effects.some((e) => e.type === 'fire')) {
        assert.ok(warning > 0.9)
        fires.push(g.elapsed)
        warning = 0
      }
      g.shots.length = 0
      g.effects.length = 0
    }
    assert.equal(fires.length, 2)
    assert.ok(Math.abs(fires[1] - fires[0] - interval) < 0.05)
    if (specs[model].role === 'Medium' || model === 'luchs') assert.ok(Math.abs(u.x) > 3)
    if (model === 'pak') assert.equal(u.traveled, 0)
    if (model === 'squad') assert.ok(u.traveled >= 3)
  })
}
test('tactical flankers move during reload and the heavy tank keeps its distance', () => {
  const units = []
  for (const enemy of ['panzer', 'panther', 'tiger']) {
    const g = duel(enemy),
      u = g.enemies[0]
    advance(g, 2.5)
    const first = { x: u.x, z: u.z }
    advance(g, 2.6)
    assert.ok(dist(first, u) > 2)
    units.push(u)
  }
  assert.ok(units[0].x * units[1].x < 0)
  assert.ok(units[2].z < Math.min(units[0].z, units[1].z))
})
test('a blocked firing lane causes a reposition instead of repeated shots into a wreck', () => {
  const g = duel('panzer', 'jumbo', 31),
    u = g.enemies[0]
  add(g, 'wreck', 0, 37, 1.6)
  assert.ok(g.cover(u))
  const q = planManeuver(g, u, g.player)
  assert.ok(q && Math.abs(q.destination.x) > 3)
  advance(g, 3.8)
  assert.ok(Math.abs(u.x) > 1.5)
  assert.ok(g.effects.every((e) => e.type !== 'fire'))
})
test('relaxed difficulty allows more reaction time than tactical', () => {
  const g = duel('panzer')
  g.tactical = false
  advance(g, 3.2)
  assert.equal(g.enemies[0].reload, 0)
  assert.equal(g.enemies[0].traveled, 0)
  advance(g, 2.5)
  assert.ok(g.enemies[0].reload > specs.panzer.reload)
})
test('woodland, smoke and intervening ridges conceal targets while the last sighting stays fixed', () => {
  const g = duel('panther'),
    p = g.player,
    u = g.enemies[0]
  const last = u.lastSeen
  assert.ok(u.spotted && last)
  add(g, 'pine', 0, 33)
  add(g, 'pine', 0, 36)
  u.x = 0.3
  g.scan()
  assert.ok(!u.spotted)
  assert.deepEqual(u.lastSeen, last)
  g.shoot(u, 'AP', 36)
  g.scan()
  assert.ok(u.spotted)
  g.props.cells.clear()
  u.flash = 0
  g.smoke.push({ x: 0, z: 33, life: 3, radius: 2 })
  assert.equal(visible(g, p, u, 36), false)
  g.smoke = []
  assert.ok(visible(g, p, u, 36))
  let hill = false
  for (let z = -50; z <= 40 && !hill; z += 2) {
    const start = unit('jumbo', -30, z, 0),
      end = unit('luchs', 0, z, 0)
    hill = height(start.x, z) < 0.8 && height(end.x, z) < 0.8 && !visible(g, start, end, 36)
  }
  assert.ok(hill)
})
test('a stationary ambush is harder to see and damaged optics reduce spotting range', () => {
  const g = duel('pak', 'jumbo', 13),
    u = g.enemies[0]
  assert.equal(u.spotted, false)
  u.speed = 1
  g.scan()
  assert.equal(u.spotted, true)
  g.player.faults.optics = 2
  assert.ok(viewRange(g.player) < 25)
  g.scan()
  assert.equal(u.spotted, false)
})
test('hits disable tracks, gun, traverse, engine and optics until automatic repairs finish', () => {
  const g = duel('pak', 'sherman', -33),
    p = g.player
  strike(g, p, { lateral: 0.85, yaw: Math.PI })
  assert.equal(p.faults.track, 7)
  advance(g, 6.95, { throttle: 1 })
  assert.equal(p.z, 43)
  advance(g, 0.25, { throttle: 1 })
  assert.ok(p.z < 43)
  assert.ok(g.effects.some((e) => e.call === 'fixed'))
  p.faults.gun = 1
  p.faults.ring = 1
  advance(g, 0.5, { fire: true, target: offset(p, Math.PI / 2, 20) })
  assert.equal(g.fired, 0)
  assert.ok(p.gun < 0.33)
  advance(g, 1, { fire: true })
  assert.equal(g.fired, 1)
  const baseline = g.traction(p)
  p.faults.engine = 1
  assert.ok(g.traction(p) < baseline * 0.6)
  advance(g, 1.5)
  assert.equal(p.faults.engine, 0)
  assert.equal(p.faults.ring, 0)
})
test('non-penetrating AP leaves an impact scar and a deflected tracer', () => {
  const g = duel('panzer')
  strike(g, g.player, { yaw: Math.PI })
  assert.equal(g.player.hp, specs.jumbo.hp)
  assert.equal(g.player.scars.length, 1)
  assert.ok(!g.player.scars[0].pierced)
  assert.ok(g.effects.some((e) => e.type === 'ricochet' && Number.isFinite(e.yaw)))
})
test('a burning wreck blocks shells and gives a delayed secondary explosion', () => {
  const g = new Battle()
  advance(g, 3, { fire: true, target: g.enemies[0] })
  assert.ok(g.effects.some((e) => e.type === 'secondary'))
  assert.equal(g.cover({ x: 0, z: 20 }).kind, 'wreck')
  assert.ok(g.smoke.length)
  advance(g, 15)
  assert.ok(!g.smoke.length)
  assert.equal(g.cover({ x: 0, z: 20 }).kind, 'wreck')
})
test('HE craters outlive smoke, and successive hits bring down a farmhouse', () => {
  const g = duel('panzer', 'sherman', -31)
  const cabin = add(g, 'cabin', 0, 31, 3.7)
  g.ammo = 'HE'
  advance(g, 0.6, { fire: true, target: cabin })
  assert.ok(g.craters.length && g.smoke.length)
  assert.equal(cabin.broken, false)
  advance(g, 4.2, { fire: true, target: cabin })
  assert.ok(cabin.broken && g.effects.some((e) => e.type === 'collapse'))
  advance(g, 6)
  assert.ok(!g.smoke.length && g.craters.length)
  assert.equal(g.cover({ x: 0, z: 24 }).kind, 'ruin')
})
test('a moving heavy tank fells a small tree but a light tank cannot push the same trunk over', () => {
  for (const model of ['stuart', 'jumbo']) {
    const g = duel('luchs', model, -55)
    const trunk = add(g, 'pine', 0, 37, 0.8, 0.91)
    advance(g, 3.5, { throttle: 1 })
    assert.equal(trunk.broken, model === 'jumbo')
    assert.equal(
      g.effects.some((e) => e.type === 'fall'),
      trunk.broken
    )
  }
})
test('mud and snow slow travel and the bridge keeps its deck dry', () => {
  const g = new Battle(),
    p = g.player
  const dry = g.traction(p)
  assert.equal(wetness(1.25, 19.7), 0)
  g.winter = true
  assert.ok(g.traction(p) < dry)
  g.winter = false
  p.x = -2.65
  p.z = 38.4
  assert.ok(g.traction(p) < dry * 0.8)
  advance(g, 1.1, { throttle: 1 })
  assert.ok(p.mud > 0.05)
})
test('the reserve arrives down the village road without increasing the mission count', () => {
  const g = new Battle()
  g.kills = 3
  advance(g, 16, { steer: 0.001 })
  assert.ok(g.reserve)
  assert.ok(g.enemies.at(-1).z > -34)
  assert.equal(g.enemies.length, 8)
})
for (const model of roster) {
  test(model + ' can clear the winter patrol with ordinary controls', () => {
    const moving = patrol(model, false, true)
    const finished = moving.status === 'victory' ? moving : patrol(model, false, true, true)
    assert.equal(finished.status, 'victory')
    assert.equal(finished.kills, 8)
    assert.ok(finished.player.hp > 0)
  })
}
