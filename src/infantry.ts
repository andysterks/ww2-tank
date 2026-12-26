import { angle, bounds, clamp, delta, dist, height, offset, specs, type Point } from './data.ts'
import type { Battle, Shot, Unit } from './sim.ts'
import { obstruction, type Order } from './tactics.ts'
import { intersection } from './visibility.ts'
import type { Prop } from './world.ts'

export const training = {
  green: { reaction: 2.15, error: 0.183, shock: 1.35, memory: 4, speed: 0.91 },
  regular: { reaction: 1.69, error: 0.105, shock: 1, memory: 6, speed: 1 },
  veteran: { reaction: 1.45, error: 0.064, shock: 0.73, memory: 8, speed: 1.1 },
}
type Experience = keyof typeof training
type Phase = 'watch' | 'relocate' | 'hide' | 'peek' | 'pinned' | 'withdraw'
export interface Squad {
  experience: Experience
  // Bits 0 and 1 correspond to the two individual figures. The survivor takes the launcher.
  members: number
  phase: Phase
  pinned: number
  flushed: number
  crouch: number
  spread: number
  lastShot?: Point
  lastThreat?: Point
  nextReport: number
  shift: boolean
  deployed: boolean
}
export const newSquad = (experience: Experience = 'regular'): Squad => ({
  experience,
  members: 3,
  phase: 'watch',
  pinned: 0,
  flushed: 0,
  crouch: 0,
  spread: 0,
  nextReport: 0,
  shift: false,
  deployed: false,
})

export const bodyRadius = 0.235
export function soldierOffset(s: Squad, index: number) {
  const side = index ? 1 : -1
  return { x: side * (0.62 + 0.18 * s.spread), z: side * (0.19 + 0.43 * s.spread) }
}
export function soldierPosition(u: Unit, index: number) {
  const { x, z } = soldierOffset(u.squad!, index)
  return offset(offset(u, u.gun, -z), u.gun + Math.PI / 2, x)
}
export const torsoHeight = (s: Squad) => 1.06 - 0.46 * s.crouch

// The squad's movement circle is intentionally much wider than its two AP targets.
// A round going between the figures must keep travelling to the next obstacle.
export function traceSoldiers(u: Unit, shot: Shot, sin: number, cos: number, travel: number) {
  const s = u.squad!
  if (dist(shot, u) > travel + 1.5) return
  let best
  for (let i = 0; i < 2; i++) {
    if (!(s.members & (1 << i))) continue
    const body = soldierPosition(u, i)
    const d = intersection(shot, body, bodyRadius, sin, cos)
    if (d > travel) continue
    const y = shot.y0 + (shot.traveled + d) * shot.slope - height(body.x, body.z)
    if (y < 0 || y > 1.77 - s.crouch * 0.59) continue
    best = { distance: d, member: i }
    travel = d
  }
  return best
}

// Never give a squad the shooter's location through cover. Its only new
// information is where the blast, destroyed cover or casualty actually was.
export function suppress(u: Unit, at: Point, duration: number, panic = false) {
  const s = u.squad
  if (!s || !u.hp) return
  const shock = training[s.experience].shock
  s.pinned = Math.max(s.pinned, duration * shock)
  s.phase = 'pinned'
  s.shift = true
  s.lastThreat = { x: at.x, z: at.z }
  if (panic || s.experience === 'green') u.retreat = Math.max(u.retreat, 3.8 * shock)
  u.order = undefined
  u.alert = u.warning = u.nextDecision = u.speed = 0
}

export function firedFrom(u: Unit) {
  const s = u.squad!
  s.lastShot = { x: u.x, z: u.z }
  s.phase = 'relocate'
  s.shift = true
  u.flank *= -1
}

// Prefer cover on the far side of a solid prop. Bushes and shell holes
// afford concealment, but score below masonry or an abandoned vehicle.
function protection(q: Point, target: Point, props: Prop[], g: Battle) {
  const a = angle(q, target)
  const x = Math.sin(a),
    z = Math.cos(a)
  let value = 0
  for (const o of props) {
    if (o.broken || o.kind === 'post' || dist(q, o) > o.radius + 2.3) continue
    if (intersection(q, o, o.radius * 1.05, x, z) > 2.65) continue
    const weight =
      o.kind === 'bush'
        ? 3.7
        : o.kind === 'pine' || o.kind === 'oak'
          ? 5.3
          : o.kind === 'wall' || o.kind === 'wreck' || o.kind === 'ruin' || o.kind === 'cabin'
            ? 7
            : 5.9
    value = Math.max(value, weight)
  }
  if (g.craters.some((c) => dist(c, q) < c.radius * 0.86)) value = Math.max(value, 4.4)
  return value
}

function reachable(from: Unit, q: Point, props: Prop[], neighbors: Unit[]) {
  const dx = q.x - from.x,
    dz = q.z - from.z
  const length2 = dx * dx + dz * dz
  if (length2 < 0.4 || Math.max(Math.abs(q.x), Math.abs(q.z)) > bounds - 1) return false
  for (const o of props) {
    const x = o.x - from.x,
      z = o.z - from.z
    const t = clamp((x * dx + z * dz) / length2)
    if (t > 0 && (x - t * dx) ** 2 + (z - t * dz) ** 2 < (o.radius + from.radius * 0.78) ** 2) return false
  }
  return neighbors.every((e) => dist(q, e) > e.radius + from.radius)
}

// Search only the local neighborhood, once per decision. Candidates include
// the back and both edges of cover, craters, and short open-ground dashes.
export function planFootMove(g: Battle, u: Unit, target: Point, peek: boolean): Order | undefined {
  const s = u.squad!
  const reach = peek ? 5.2 : 7.6
  const nearby = g.props.near(u, reach + 4).filter((o) => !o.broken && dist(u, o) < reach + o.radius + 1)
  const neighbors = g.enemies.filter((e) => e !== u && e.hp && dist(e, u) < reach + 7)
  const bearing = angle(u, target)
  const withdrawing = u.retreat > 0
  const baseDistance = dist(u, target)
  let best = -Infinity,
    goal: Point | undefined
  const consider = (q: Point) => {
    const walk = dist(u, q)
    if (walk > reach || (!peek && walk < 2.2) || !reachable(u, q, nearby, neighbors)) return
    const home = dist(q, u.home)
    if (home > 13 && home > dist(u, u.home)) return
    const d = dist(q, target)
    if (d < Math.min(5.2, baseDistance)) return
    const across = Math.sin(angle(u, q) - bearing) * u.flank
    let score = across * 1.35 - Math.abs(d - 14) * 0.29 - Math.max(0, home - 8) * 0.82
    if (peek) {
      const blocked = obstruction(g, q, target)
      score += blocked ? -4 - Math.max(0, 2.5 - dist(q, blocked)) : 8
      score -= walk * 0.74 + Math.max(0, d - 18) * 0.92
      if (s.lastShot) score -= Math.max(0, 3.4 - dist(s.lastShot, q)) * 2.8
    } else {
      score += protection(q, target, nearby, g) * 1.85 - Math.abs(walk - 4.9) * 0.45
      if (withdrawing) score += (d - baseDistance) * 1.28
    }
    for (const e of neighbors) {
      if (!e.squad) continue
      const separation = dist(q, e.order?.destination ?? e)
      score -= Math.max(0, 6.5 - separation) * 1.9
    }
    if (score > best) {
      best = score
      goal = q
    }
  }
  for (const o of nearby) {
    if (o.kind === 'post') continue
    const a = angle(target, o),
      r = o.radius + u.radius * 0.78 + 0.18
    for (const k of peek ? [-1.65, 1.65] : [0, -0.45, 0.45]) consider(offset(o, a + k, r))
  }
  if (!peek) for (const c of g.craters) if (dist(u, c) <= reach) consider(c)
  for (let i = 0; i < 16; i++) {
    const a = bearing + (i * Math.PI) / 8
    consider(offset(u, a, peek ? 1.8 : 3))
    consider(offset(u, a, peek ? 4.2 : 5.3))
  }
  if (!goal) return
  return { destination: goal, reverse: false, until: g.elapsed + 0.65 + dist(u, goal) / 2.25 }
}

function report(g: Battle, u: Unit) {
  const s = u.squad!
  if (!g.tactical || g.elapsed < s.nextReport) return
  s.nextReport = g.elapsed + 1.25
  for (const other of g.enemies) {
    if (!other.squad || !other.hp || other === u || dist(other, u) > 21) continue
    if (other.lastContact && other.lost < 1.25) continue
    other.lastContact = { ...u.lastContact! }
    other.lost = 1.25
  }
}

// Return true only while the team can use the shared aim/warning/fire logic.
// A second team can reposition on a report but must see the tank for itself.
export function infantryStep(g: Battle, u: Unit, contact: Unit | undefined, dt: number) {
  const s = u.squad!
  const profile = training[s.experience]
  s.flushed = Math.max(0, s.flushed - dt)
  if (!s.deployed) {
    s.deployed = true
    // An unengaged team can prepare an ambush along its assigned facing.
    // Teams already behind a wall keep their starting position.
    if (!contact && !u.lastContact && !s.shift) {
      const facing = offset(u, u.gun, 14)
      const props = g.props.near(u, 12)
      if (!protection(u, facing, props, g)) {
        const order = planFootMove(g, u, facing, false)
        if (order && protection(order.destination, facing, props, g)) {
          u.order = order
          s.phase = 'relocate'
        }
      }
    }
  }
  const duck = s.pinned > 0 || s.phase === 'hide'
  s.crouch += clamp((duck ? 1 : 0) - s.crouch, -dt * 5, dt * 7)
  s.spread += clamp((u.retreat ? 1 : 0) - s.spread, -dt * 2, dt * 2)
  if (contact) {
    u.lastContact = { x: contact.x, z: contact.z }
    u.lost = 0
    if (!s.pinned) report(g, u)
  } else {
    u.lost += dt
    if (u.lost > (g.tactical ? profile.memory : 3)) u.lastContact = undefined
    u.alert = 0
  }
  if (s.pinned > 0) {
    s.pinned = Math.max(0, s.pinned - dt)
    return false
  }
  if (u.warning && contact && u.spotted) return true
  u.warning = 0
  const threat = u.lastContact ?? s.lastThreat
  if (u.order && (g.elapsed >= u.order.until || dist(u, u.order.destination) < 0.18)) {
    u.order = undefined
    s.phase = s.phase === 'peek' ? 'watch' : 'hide'
    u.nextDecision = g.elapsed + 0.23
  }
  if (s.shift && threat) {
    s.phase = u.retreat ? 'withdraw' : 'relocate'
    u.order = planFootMove(g, u, threat, false)
    if (!u.order) s.phase = 'hide'
    s.shift = false
    s.lastThreat = undefined
    u.nextDecision = g.elapsed + 0.6
  }
  if (!u.order && (u.retreat || u.reload > (g.tactical ? 2.55 : 3.2))) {
    s.phase = 'hide'
    return false
  }
  if (!u.order && !u.lastContact) {
    s.phase = 'hide'
    return false
  }
  if (!u.order && u.lastContact) {
    const clear = contact && dist(u, contact) <= 19 && !obstruction(g, u, contact)
    const coveredByAlly =
      g.tactical &&
      contact &&
      g.enemies.some(
        (e) =>
          e !== u &&
          e.squad &&
          e.hp &&
          e.warning > 0 &&
          dist(e, u) < 18 &&
          e.targetSlot === g.players.indexOf(contact)
      )
    if (clear && !coveredByAlly) {
      s.phase = 'watch'
      if (u.spotted && s.crouch < 0.25) return true
    }
    if (g.elapsed >= u.nextDecision && (!clear || coveredByAlly)) {
      u.order = planFootMove(g, u, u.lastContact, true)
      u.nextDecision = g.elapsed + 0.85
      if (u.order) s.phase = 'peek'
    }
  }
  if (u.order) {
    const destination = u.order.destination
    u.yaw = angle(u, destination)
    u.gun += clamp(delta(u.gun, u.yaw), -5.8 * dt, 5.8 * dt)
    u.speed = specs.squad.speed * profile.speed * (g.tactical ? 1 : 0.82) * (u.retreat ? 1.16 : 1)
    g.move(u, Math.min(dist(u, destination), u.speed * dt))
  }
  return false
}
