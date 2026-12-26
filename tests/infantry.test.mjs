import { test } from 'node:test'
import assert from 'node:assert/strict'
import { Battle, unit } from '../src/sim.ts'
import { angle, dist, specs } from '../src/data.ts'
import { obstruction } from '../src/tactics.ts'
import { soldierPosition, suppress, planFootMove } from '../src/infantry.ts'
import { frame, terrain } from '../server/frames.ts'
import { Replica } from '../src/replica.ts'

const dt = 1 / 60
function sandbox() {
  const g = new Battle()
  g.status = 'playing'
  g.props.items = []
  g.props.cells.clear()
  const u = unit('squad', 0, 29, Math.PI)
  g.enemies = [u]
  g.scan()
  return { g, u, p: g.player }
}
function place(g, kind, x, z, radius = 1) {
  const o = { x, z, radius, kind, broken: false, scale: 1, yaw: 0, variant: 0 }
  g.props.items.push(o)
  g.props.index(o)
  return o
}
function step(g, seconds, control) {
  for (let i = 0; i < Math.round(seconds / dt); i++) g.stepTeam(dt, [control])
}
function shoot(g, target, ammo = 'AP', high = false) {
  const p = g.player
  p.gun = angle(p, target)
  g.shoot(p, ammo, ammo === 'HE' ? dist(p, target) : 36, high, target)
  step(g, 0.45)
}
test('AP passes between two soldiers and can still strike a vehicle farther downrange', () => {
  const { g, u } = sandbox()
  const rear = unit('luchs', 0, 21, Math.PI)
  g.enemies.push(rear)
  shoot(g, u)
  assert.equal(u.hp, specs.squad.hp)
  assert.equal(u.squad.members, 3)
  assert.ok(u.squad.pinned > 0, 'crew reacts to the nearby vehicle loss')
  assert.equal(rear.hp, 0)
  assert.equal(g.hits, 1)
})
test('a clean AP miss has no blast or suppression', () => {
  const { g, u } = sandbox()
  shoot(g, u)
  assert.equal(u.squad.pinned, 0)
  assert.equal(u.hp, specs.squad.hp)
  assert.equal(g.hits, 0)
  assert.ok(g.shots[0].z < u.z)
})
test('AP needs a precise low hit on a living soldier, with no splash or hits in the empty space', () => {
  for (const first of [0, 1]) {
    const { g, u } = sandbox()
    const q = soldierPosition(u, first)
    shoot(g, q, 'AP', true)
    assert.equal(g.hits, 0)
    shoot(g, { x: q.x * 1.5, z: q.z })
    assert.equal(g.hits, 0)
    shoot(g, q)
    assert.equal(u.hp, specs.squad.hp / 2)
    assert.equal(u.squad.members, 1 << (1 - first))
    assert.ok(u.squad.pinned > 0 && u.squad.crouch > 0.9)
    assert.equal(g.kills, 0)
    shoot(g, soldierPosition(u, first))
    assert.equal(g.hits, 1)
    shoot(g, soldierPosition(u, 1 - first))
    assert.equal(g.hits, 2)
    assert.equal(g.kills, 1)
    assert.equal(g.status, 'victory')
  }
})
test('player gun waits until aligned with the individual body before releasing AP', () => {
  const { g, u } = sandbox()
  const target = soldierPosition(u, 0)
  step(g, 0.35, { target, throttle: 0, steer: 0, fire: true, high: false, ammo: 'AP' })
  assert.equal(g.fired, 1)
  assert.equal(g.hits, 1)
  assert.equal(u.squad.members, 2)
})
test('HE clears foliage, destroys cover and hits hidden teams with one scored shell', () => {
  const { g, u } = sandbox()
  const other = unit('squad', 2.7, 30, Math.PI)
  g.enemies.push(other)
  const wall = place(g, 'wall', 0, 31)
  const bush = place(g, 'bush', -1.1, 29)
  const tree = place(g, 'oak', 3.6, 32)
  g.smoke.push({ x: 0, z: 35, radius: 3, life: 3 })
  g.scan()
  assert.ok(!u.spotted && !other.spotted)
  shoot(g, wall, 'HE')
  assert.ok(wall.broken && tree.broken && bush.broken)
  assert.equal(g.kills, 2)
  assert.equal(g.hits, 1)
  assert.equal(g.fired, 1)
  assert.equal(g.status, 'victory')
})
test('an AP hit on a wall does not hurt or penetrate to a soldier behind it', () => {
  const { g, u } = sandbox()
  const wall = place(g, 'wall', 0, 31)
  shoot(g, soldierPosition(u, 1))
  assert.equal(wall.hits, 1)
  assert.equal(u.hp, specs.squad.hp)
  assert.equal(g.hits, 0)
})
test('the HE hint measures the first impact, and a distant obstacle still blocks the shot', () => {
  const { g, u } = sandbox()
  place(g, 'wall', 0, 31)
  assert.ok(g.blastReaches(u))
  const tree = place(g, 'pine', 0, 35)
  assert.equal(g.blastReaches(u), false)
  shoot(g, u, 'HE')
  assert.ok(tree.broken && u.squad.pinned)
  assert.equal(u.hp, specs.squad.hp)
  assert.equal(g.hits, 0)
})
test('teams set up in cover before contact and a surviving team can be concealed again', () => {
  const { g, u, p } = sandbox()
  const tree = place(g, 'oak', 3.6, 30)
  p.z = 57
  step(g, 3.5)
  assert.ok(u.traveled > 2 && u.squad.crouch > 0.9)
  assert.equal(obstruction(g, u, p), tree)
  assert.ok(!u.spotted)
  u.squad.flushed = 1
  g.scan()
  assert.ok(u.spotted)
  step(g, 1.2)
  assert.ok(!u.spotted)
  assert.equal(u.squad.flushed, 0)
})
test('HE near miss cancels an imminent shot, pins both soldiers and flushes them out of concealment', () => {
  const { g, u } = sandbox()
  step(g, 2)
  assert.ok(u.warning > 0)
  shoot(g, { x: 6.7, z: u.z }, 'HE')
  assert.equal(u.warning, 0)
  assert.ok(u.squad.pinned > 1 && u.squad.crouch > 0.7 && !u.reload)
  assert.equal(u.hp, specs.squad.hp)
  const tree = place(g, 'pine', 0, 31.1)
  g.scan()
  assert.ok(u.spotted)
  step(g, 0.72)
  assert.ok(!g.effects.some((e) => e.type === 'fire' && e.enemy))
  tree.broken = true
  step(g, 2.25)
  assert.ok(u.traveled > 1)
})
test('a broken hiding place makes a team scatter even without direct damage', () => {
  const { g, u } = sandbox()
  const bush = place(g, 'bush', 0, 31.3)
  shoot(g, bush)
  assert.ok(bush.broken && u.squad.pinned && u.retreat > 0)
  assert.equal(g.hits, 0)
  step(g, 1.55)
  assert.ok(u.traveled > 1 && dist(u, g.player) > 14)
})
for (const kind of ['wall', 'wreck', 'pine', 'bush', 'rock', 'cabin', 'ruin']) {
  test('squad uses ' + kind + ' for cover during reload and shoots from a different position', () => {
    const { g, u } = sandbox()
    const prop = place(g, kind, 3.6, 30, kind === 'cabin' || kind === 'ruin' ? 2.55 : 1)
    const shots = []
    let hid = false
    for (let i = 0; i < 60 * 16 && shots.length < 2; i++) {
      step(g, dt)
      if (u.reload > 0 && u.squad.crouch > 0.9 && obstruction(g, u, g.player) === prop) hid = true
      if (g.effects.some((e) => e.type === 'fire' && e.enemy)) {
        assert.equal(obstruction(g, u, g.player), undefined)
        assert.ok(u.spotted)
        shots.push({ x: u.x, z: u.z, time: g.elapsed })
      }
      g.effects.length = g.shots.length = 0
    }
    assert.equal(shots.length, 2)
    assert.ok(hid)
    assert.ok(dist(shots[0], shots[1]) > 1.5)
    assert.ok(shots[1].time - shots[0].time >= specs.squad.reload - 0.05)
    assert.ok(!prop.broken)
  })
}
test('a shell hole offers cover and nearby squads reserve different positions', () => {
  const { g, u, p } = sandbox()
  const crater = { x: 4.2, z: 29, radius: 2.18 }
  g.craters.push(crater)
  const best = planFootMove(g, u, p, false)
  assert.ok(best && dist(best.destination, crater) < crater.radius)
  const ally = unit('squad', 7.5, 28, Math.PI)
  ally.order = best
  g.enemies.push(ally)
  const alternative = planFootMove(g, u, p, false)
  assert.ok(alternative && dist(ally.order.destination, alternative.destination) > 3.5)
})
test('a second team can act on a report without seeing through a building or tracking a hidden tank', () => {
  const { g, u, p } = sandbox()
  const ally = unit('squad', 10, 29, Math.PI)
  g.enemies.push(ally)
  place(g, 'cabin', 6, 34.6, 3.3)
  g.scan()
  step(g, 0.25)
  assert.ok(u.lastContact && ally.lastContact && ally.lost > 0)
  assert.ok(!ally.warning && ally.traveled > 0)
  const known = { ...ally.lastContact }
  p.x = 50
  step(g, 0.25)
  assert.deepEqual(ally.lastContact, known)
  step(g, 9)
  assert.ok(!ally.lastContact && !u.lastContact)
  assert.ok(!g.effects.some((e) => e.type === 'fire'))
})
test('a nearby team waits while its partner aims, then covers their retreat', () => {
  const { g, u } = sandbox()
  const mate = unit('squad', 7, 29, Math.PI)
  g.enemies.push(mate)
  g.scan()
  let moved = false
  const fired = new Set()
  for (let i = 0; i < 60 * 12; i++) {
    step(g, dt)
    assert.ok(!(u.warning && mate.warning))
    if (u.warning && mate.traveled > 0) moved = true
    for (const e of g.shots) fired.add(e.owner)
    g.shots.length = 0
  }
  assert.ok(moved)
  assert.equal(fired.size, 2)
})
test('veterans recover their nerve sooner, and observed casualties force nearby teams to withdraw', () => {
  const { g, u } = sandbox()
  const veteran = unit('squad', 5, 28, Math.PI)
  veteran.squad.experience = 'veteran'
  u.squad.experience = 'green'
  g.enemies.push(veteran)
  for (const team of [u, veteran]) suppress(team, g.player, 1)
  assert.ok(u.squad.pinned > veteran.squad.pinned && u.retreat > 0 && !veteran.retreat)
  shoot(g, u, 'HE')
  assert.equal(u.hp, 0)
  assert.ok(veteran.retreat && veteran.squad.pinned)
})
test('co-op replicates surviving soldiers, posture and suppression without sending AI plans', () => {
  const g = new Battle('sherman', false, ['stuart'])
  const u = g.enemies[1]
  g.props.cells.clear()
  Object.assign(u, { x: 0, z: 30, gun: Math.PI, yaw: Math.PI })
  g.status = 'playing'
  g.scan()
  shoot(g, soldierPosition(u, 0))
  const packet = frame(g)
  assert.deepEqual(Object.keys(packet.enemies[1].squad).sort(), ['crouch', 'members', 'pinned', 'spread'])
  const view = new Replica(
    {
      members: [
        { id: 0, tank: 'sherman' },
        { id: 1, tank: 'stuart' },
      ],
      winter: false,
      tactical: true,
    },
    1
  )
  view.terrain(structuredClone(terrain(g)))
  view.frame(structuredClone(packet))
  const other = view.game.enemies[1]
  assert.equal(other.squad.members, 2)
  assert.ok(other.squad.pinned > 0 && other.squad.crouch > 0.9)
  assert.ok(dist(soldierPosition(u, 1), soldierPosition(other, 1)) < 0.01)
  u.spotted = false
  assert.equal(frame(g).enemies[1], null)
})
