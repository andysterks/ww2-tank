import {
  angle,
  bounds,
  clamp,
  delta,
  dist,
  height,
  offset,
  sight,
  specs,
  type Model,
  type Point,
} from './data.ts'
import { traceSoldiers } from './infantry.ts'
import type { Battle, Shot, Unit } from './sim.ts'
import type { Prop } from './world.ts'
import { viewRange } from './visibility.ts'

export const stations = ['driver', 'gunner', 'commander'] as const
export type Station = (typeof stations)[number]
export type CrewView = 'first' | 'overhead'
export type Mark = Point & { life: number; model?: Model; y: number }
export interface CrewState {
  view: CrewView
  elevation: number
  mark?: Mark
}
export type Aim = { bearing: number; elevation: number }
export const radians = Math.PI / 180
export const traverse = 24 * radians
export const depression = -12 * radians
export const elevationLimit = 25 * radians
export const boreHeight = 2.31
export const cupolaHeight = 3.5
export const stationName = (job: Station) => job[0].toUpperCase() + job.slice(1)
export const degrees = (a: number) =>
  (((Math.round(a / radians) % 360) + 360) % 360).toString().padStart(3, '0') + '°'
export const normalize = (yaw: number) => delta(0, yaw)

// Distance along a ray to a box in the object's own reference frame.
// Intersect vertical and horizontal intervals, so an elevated round can clear
// a wall and a descending round can hit the roof or the ground behind it.
function hitBox(
  ray: Shot,
  sin: number,
  cos: number,
  limit: number,
  center: Point,
  yaw: number,
  halfWidth: number,
  halfLength: number,
  floor: number,
  roof: number
) {
  const s = Math.sin(yaw),
    c = Math.cos(yaw),
    x = ray.x - center.x,
    z = ray.z - center.z
  let near = 0,
    far = limit
  function slab(at: number, dir: number, min: number, max: number) {
    if (Math.abs(dir) < 1e-8) return at >= min && at <= max
    const a = (min - at) / dir,
      b = (max - at) / dir
    near = Math.max(near, Math.min(a, b))
    far = Math.min(far, Math.max(a, b))
    return near <= far
  }
  if (
    !slab(x * c + z * s, sin * c - cos * s, -halfWidth, halfWidth) ||
    !slab(z * c - x * s, -cos * c - sin * s, -halfLength, halfLength) ||
    !slab(ray.y0 + ray.traveled * ray.slope, ray.slope, floor, roof)
  )
    return Infinity
  return near
}

const sizes: Record<Prop['kind'], [number, number, number]> = {
  wall: [1.89, 0.32, 1.3],
  logs: [1.13, 2, 2.03],
  post: [0.15, 0.15, 6.5],
  truck: [1.18, 2.84, 2.47],
  hedgehog: [0.81, 0.81, 1.77],
  rock: [1.08, 0.9, 1.38],
  wreck: [1.38, 2.69, 2.38],
  cabin: [3.16, 2.75, 5.2],
  ruin: [3.06, 2.3, 2.86],
  bush: [1.05, 1.05, 1.6],
  oak: [0.59, 0.59, 8.1],
  pine: [0.41, 0.41, 11],
}
type Contact = {
  distance: number
  target?: Unit
  obstacle?: Prop
  member?: number
  high?: boolean
  ground?: boolean
}

// Both the optic and the server shell integrate along the same line. A
// local sight may only range contacts the crew has actually spotted.
export function traceSight(g: Battle, ray: Shot, travel: number, visibleOnly = false): Contact {
  const sin = Math.sin(ray.yaw),
    cos = Math.cos(ray.yaw)
  let hit: Contact = { distance: travel }
  const below = (d: number) =>
    height(ray.x + d * sin, ray.z - d * cos) >= ray.y0 + (ray.traveled + d) * ray.slope
  for (let t = 0; t < travel; t += 0.36) {
    let end = Math.min(t + 0.36, travel)
    if (!below(end)) continue
    let low = t
    for (let i = 0; i < 7; i++) {
      const mid = (low + end) * 0.5
      if (below(mid)) end = mid
      else low = mid
    }
    hit = { distance: end, ground: true }
    break
  }
  for (const o of g.props.near(offset(ray, ray.yaw, travel / 2), travel / 2 + 5)) {
    if (o.broken) continue
    const def = sizes[o.kind]
    const y = height(o.x, o.z)
    const d = hitBox(
      ray,
      sin,
      cos,
      hit.distance,
      o,
      -o.yaw,
      def[0] * o.scale,
      def[1] * o.scale,
      y - 0.3,
      y + def[2] * o.scale
    )
    if (d <= hit.distance) hit = { distance: d, obstacle: o }
  }
  for (const u of g.enemies) {
    if (!u.hp || (visibleOnly && !u.spotted)) continue
    if (u.squad) {
      const found = traceSoldiers(u, ray, sin, cos, hit.distance)
      if (found && found.distance <= hit.distance)
        hit = { distance: found.distance, target: u, member: found.member }
      continue
    }
    const spec = specs[u.model],
      y = height(u.x, u.z)
    const pak = u.model === 'pak',
      h = pak ? 2.15 : u.model === 'luchs' ? 1.61 : 1.9
    const hull = hitBox(
      ray,
      sin,
      cos,
      hit.distance,
      u,
      pak ? u.gun : u.yaw,
      spec.width * 0.49,
      pak ? 1.4 : spec.length * 0.48,
      y + 0.14,
      y + h
    )
    if (hull < hit.distance) hit = { distance: hull, target: u }
    if (pak) continue
    const turret = hitBox(
      ray,
      sin,
      cos,
      hit.distance,
      offset(u, u.yaw, spec.length * 0.068),
      u.gun,
      spec.width * 0.365,
      spec.width * 0.39,
      y + h - 0.04,
      y + h + (u.model === 'luchs' ? 0.72 : 0.88)
    )
    if (turret < hit.distance) hit = { distance: turret, target: u, high: true }
  }
  return hit
}

export function sightRay(p: Unit, yaw: number, elevation: number, eye = boreHeight): Shot {
  return {
    x: p.x,
    z: p.z,
    owner: p,
    ammo: 'AP',
    yaw,
    y0: height(p.x, p.z) + eye,
    slope: Math.tan(elevation),
    range: sight,
    traveled: 0,
    high: false,
  }
}

export type Designation = Aim | Point
export function designate(g: Battle, request: Designation, gunner = false): Mark | undefined {
  const p = g.player,
    limit = viewRange(p)
  let point: Point, contact: Unit | undefined
  if ('bearing' in request) {
    const ray = sightRay(p, request.bearing, request.elevation, gunner ? boreHeight : cupolaHeight)
    const hit = traceSight(g, ray, limit, true)
    point = offset(p, request.bearing, hit.distance)
    contact = hit.target
    // A high ray into empty sky cannot mark the ground at maximum range.
    if (!contact && !hit.ground && !hit.obstacle && request.elevation > 0.04) return
    // Allow a small angular margin around a visible figure. A wall or
    // tree between the observer and the figure always wins.
    if (!contact)
      for (const u of g.enemies) {
        if (!u.spotted || !u.hp) continue
        const d = dist(p, u)
        if (d > limit || d > hit.distance + 0.35 || (contact && d >= dist(contact, p))) continue
        const y = ray.y0 + d * ray.slope - height(u.x, u.z)
        if (y < -0.16 || y > (u.squad ? 1.93 : 2.95)) continue
        if (Math.abs(delta(request.bearing, angle(p, u))) < Math.atan2(u.radius * 0.89, d)) contact = u
      }
  } else {
    if (dist(p, request) > limit + 0.5) return
    point = request
    contact = g.enemies.find((u) => u.spotted && u.hp && dist(u, point) < u.radius + 0.45)
  }
  const location = contact ?? point
  if (dist(p, location) < 0.7 || Math.abs(location.x) > bounds || Math.abs(location.z) > bounds) return
  // Aim at the ground between the two soldiers. An HE shell passing
  // between upright figures at chest height would overshoot the team.
  return {
    x: location.x,
    z: location.z,
    y: contact ? (contact.squad ? 0.08 : 1.36) : 0.18,
    life: 12,
    model: contact?.model,
  }
}

export function bearingToMark(p: Unit, m: Mark): Aim {
  const y = height(m.x, m.z) + m.y - height(p.x, p.z) - boreHeight
  return {
    bearing: delta(p.yaw, angle(p, m)),
    elevation: clamp(Math.atan2(y, dist(p, m)), depression, elevationLimit),
  }
}
