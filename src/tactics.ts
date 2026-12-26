import { angle, bounds, clamp, delta, dist, offset, road, specs, type Point } from './data.ts'
import type { Battle, Unit } from './sim.ts'
import { intersection } from './visibility.ts'
import { soft } from './world.ts'

export interface Order {
  destination: Point
  reverse: boolean
  until: number
}
export function obstruction(g: Battle, from: Point, to: Point, ignoreWall = false) {
  const a = angle(from, to),
    sin = Math.sin(a),
    cos = Math.cos(a)
  let range = dist(from, to),
    first
  if ('radius' in to && typeof to.radius === 'number') range -= to.radius
  for (const o of g.props.near(offset(from, a, range * 0.5), range * 0.5 + 4)) {
    if (o.broken || (o.kind === 'wall' && ignoreWall)) continue
    const d = intersection(from, o, o.radius, sin, cos)
    if (d < range) {
      first = o
      range = d
    }
  }
  return first
}

// Choose a reachable firing position. Use the last observation when the player
// has disappeared. Evaluate short drives in both directions to avoid pivoting
// broadside to the player every time the tank wants to back into cover.
export function planManeuver(g: Battle, u: Unit, target: Point): Order | undefined {
  const s = specs[u.model],
    bearing = angle(u, target),
    d = dist(u, target)
  const withdrawing = u.retreat > 0 || d < 7
  const heavy = u.model === 'tiger'
  const light = u.model === 'luchs'
  const desired = heavy ? 19 : light ? 11 : 15
  const seeking = !!u.lost
  const reloading = u.reload > 1.8
  const blocked = obstruction(g, u, target)
  const stride = clamp(s.speed * (reloading ? 2.6 : 2), 4.7, 10.6)
  const nearby = g.props.near(u, stride + 5)
  let best = -Infinity,
    order: Order | undefined
  for (let i = 0; i < 16; i++) {
    const a = bearing + (i * Math.PI) / 8
    const sin = Math.sin(a),
      cos = Math.cos(a)
    let reach = stride
    for (const o of nearby) {
      if (o.broken || o.kind === 'bush' || o.kind === 'post') continue
      const t = intersection(u, o, o.radius + u.radius * 0.8, sin, cos)
      if (t < 0.01 && Math.abs(delta(a, angle(u, o))) > Math.PI / 2) continue
      reach = Math.min(reach, t - 0.22)
    }
    for (const ally of g.enemies) {
      if (ally === u || ally.hp <= 0) continue
      reach = Math.min(reach, intersection(u, ally, ally.radius + u.radius, sin, cos) - 0.3)
    }
    if (reach < 1.4) continue
    const q = offset(u, a, reach)
    if (Math.max(Math.abs(q.x), Math.abs(q.z)) > bounds - 0.7) continue
    const distance = dist(q, target)
    if (distance < 5.3) continue
    const lane = obstruction(g, q, target)
    const reverse = Math.abs(delta(u.yaw, a)) > Math.PI * 0.56
    const heading = a + (reverse ? Math.PI : 0)
    const front = Math.cos(delta(heading, angle(q, target)))
    const turn = Math.abs(delta(u.yaw, heading)) / s.turn
    const across = Math.sin(a - bearing) * u.flank
    const sideGain = Math.abs(delta(angle(target, u), angle(target, q)))
    const progress = reach / stride
    let score = progress * 2 - turn * 1.15 - clamp(road(q.x, q.z) / 5) * 1.6
    score += front * (heavy ? 3.5 : light ? 0.74 : 1.94)
    score -= Math.abs(desired - distance) * (heavy ? 0.38 : 0.28)
    if (withdrawing) score += (distance - d) * 0.87 + (reverse ? 2 : 0)
    else if (seeking || d > 23) score += (d - distance) * 0.8
    else score += across * progress * (heavy ? 1.7 : 3.65) + sideGain * (light ? 8 : 4)
    // A loaded tank wants a clear lane. While cycling the gun, it can
    // break contact briefly behind a barn, wreck, or patch of trees.
    if (!lane) score += blocked ? 7 : reloading ? 0 : 2.5
    else if (!blocked && (withdrawing || reloading)) score += 1.8
    else score -= soft(lane) ? 1 : 4
    if (score > best) {
      best = score
      order = { destination: q, reverse, until: g.elapsed + Math.min(3.4, 0.76 + turn + reach / s.speed) }
    }
  }
  if (order) u.flank = Math.sin(angle(u, order.destination) - bearing) > 0.01 ? 1 : -1
  return order
}
