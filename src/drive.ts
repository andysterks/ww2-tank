import { angle, bounds, clamp, delta, dist, specs, type Point } from './data.ts'
import type { Battle, Unit } from './sim.ts'

// Screen right and screen up are perpendicular in the image, but the pitch
// foreshortens the second axis on the ground. Undo it before applying camera yaw.
export function stickHeading(x: number, y: number, yaw: number, pitch: number) {
  return Math.atan2(x * Math.sin(pitch), -y) - yaw
}
export function stickStrength(distance: number, radius: number) {
  const dead = radius * 0.16
  return clamp((distance - dead) / (radius * 0.78 - dead)) ** 1.32
}

export interface DriveOrder {
  heading: number
  strength: number
  reverse: boolean
  precision: boolean
}
export function driveStep(p: Unit, order: DriveOrder, dt: number, traction = 1) {
  const s = specs[p.model]
  const desired = order.heading + (order.reverse ? Math.PI : 0)
  const turn = delta(p.yaw, desired)
  // Pivot at low speed. Slow down before tight turns, then accelerate out of them.
  const rate = (2.15 + s.turn * 0.96) * (1 - (0.3 * Math.abs(p.speed)) / s.speed)
  if (order.strength > 0) p.yaw += clamp(turn, -rate * dt, rate * dt)
  const error = Math.abs(delta(p.yaw, desired))
  const alignment = order.precision ? clamp(1 - error / 0.32) : clamp(Math.cos(error) * 1.4 - 0.4)
  const target = order.strength * s.speed * traction * alignment * (order.reverse ? -0.68 : 1)
  const braking = Math.abs(target) < Math.abs(p.speed) || p.speed * target < 0
  const step =
    dt *
    s.speed *
    (braking
      ? 6.5
      : (p.model === 'jumbo' ? 1.23 : p.model === 'stuart' ? 1.65 : 1.42) * Math.sqrt(traction))
  p.speed += clamp(target - p.speed, -step, step)
}

type Circle = Point & { r: number }
function obstacles(g: Battle) {
  const list: Circle[] = []
  for (const o of g.props.items) {
    if (o.broken || o.kind === 'bush') continue
    list.push({ x: o.x, z: o.z, r: o.radius + g.player.radius * 0.78 + 0.32 })
  }
  for (const u of g.enemies)
    if (u.hp > 0 && u.spotted) list.push({ x: u.x, z: u.z, r: u.radius + g.player.radius + 0.34 })
  for (const u of g.players)
    if (u !== g.player && u.hp > 0) list.push({ x: u.x, z: u.z, r: u.radius + g.player.radius + 0.34 })
  return list
}
function segmentFree(a: Point, b: Point, blocks: Circle[]) {
  const dx = b.x - a.x,
    dz = b.z - a.z,
    len2 = dx * dx + dz * dz
  if (len2 < 0.0001) return true
  for (const o of blocks) {
    const x = o.x - a.x,
      z = o.z - a.z
    const t = clamp((dx * x + dz * z) / len2)
    // A tank may already be against the obstacle. Allow moving away.
    if (t > 0 && (x - t * dx) ** 2 + (z - t * dz) ** 2 < o.r * o.r) return false
  }
  return true
}
// A one metre occupancy grid is built only when the player taps a destination.
// Search eight directions, then remove redundant intermediate steering points.
export function planRoute(g: Battle, goal: Point) {
  const p = g.player,
    blocks = obstacles(g)
  const end = { x: clamp(goal.x, -bounds, bounds), z: clamp(goal.z, -bounds, bounds) }
  if (segmentFree(p, end, blocks)) return [end]
  const size = bounds * 2 + 1,
    N = size * size
  const id = (x: number, z: number) => x + bounds + (z + bounds) * size
  const point = (i: number) => ({ x: (i % size) - bounds, z: Math.floor(i / size) - bounds })
  const parent = new Int32Array(N).fill(-1)
  for (const o of blocks) {
    for (let z = Math.max(-bounds, Math.ceil(o.z - o.r)); z <= Math.min(bounds, o.z + o.r); z++) {
      const dx = Math.sqrt(Math.max(0, o.r ** 2 - (z - o.z) ** 2))
      const left = Math.max(-bounds, Math.ceil(o.x - dx)),
        right = Math.min(bounds, Math.floor(o.x + dx))
      if (left <= right) parent.fill(-2, id(left, z), id(right, z) + 1)
    }
  }
  const start = id(Math.round(p.x), Math.round(p.z))
  const queue = new Int32Array(N)
  queue[0] = start
  parent[start] = start
  let head = 0,
    count = 1,
    best = start,
    score = dist(p, end)
  const maxCost = dist(p, end) * 2.1 + 8
  const cost = new Float32Array(N)
  while (head < count) {
    const i = queue[head++],
      q = point(i)
    const remaining = dist(q, end)
    if (remaining < score) {
      best = i
      score = remaining
    }
    if (score < 0.72) break
    if (cost[i] + remaining > maxCost) continue
    for (let dz = -1; dz <= 1; dz++)
      for (let dx = -1; dx <= 1; dx++) {
        const x = q.x + dx,
          z = q.z + dz
        if (Math.abs(x) > bounds || Math.abs(z) > bounds) continue
        const k = id(x, z)
        if (parent[k] !== -1) continue
        if (dx && dz && parent[id(q.x, z)] === -2 && parent[id(x, q.z)] === -2) continue
        parent[k] = i
        cost[k] = cost[i] + (dx && dz ? Math.SQRT2 : 1)
        queue[count++] = k
      }
  }
  if (best === start || (score > 4 && score > dist(p, end) - 3)) return []
  const path: Point[] = []
  if (score < 1 && segmentFree(point(best), end, blocks)) path.push(end)
  for (let i = best; i !== start; i = parent[i]) path.push(point(i))
  const route: Point[] = []
  let last: Point = p
  for (let j = path.length - 1; j >= 0;) {
    let k = 0
    while (k < j && !segmentFree(last, path[k], blocks)) k++
    last = path[k]
    route.push(last)
    j = k - 1
  }
  return route
}

export class TouchDrive {
  route: Point[] = []
  order?: DriveOrder
  private reverse?: boolean
  private braking = false
  private stuck = 0
  private retries = 0
  private lastDistance = Infinity
  private previous?: number
  private direction?: number
  private strength = 0
  private precision = false

  stop() {
    this.route = []
    this.reverse = undefined
    this.strength = 0
    this.precision = false
    this.braking = true
    this.stuck = 0
    this.lastDistance = Infinity
    this.retries = 0
    this.previous = undefined
    this.direction = undefined
    this.order = undefined
  }
  manual(heading: number, strength: number) {
    if (this.route.length) this.stop()
    this.precision = false
    this.strength = strength
    this.direction = heading
    if (!strength) this.reverse = undefined
    this.braking = true
  }
  go(g: Battle, goal: Point) {
    this.stop()
    this.route = planRoute(g, goal)
    this.precision = true
    return this.route.length > 0
  }
  update(g: Battle, dt: number) {
    const p = g.player
    if (this.route.length && !p.faults.track) {
      const q = this.route[0],
        d = dist(p, q)
      if (d < (this.route.length === 1 ? 0.34 : 0.56)) {
        this.route.shift()
        this.lastDistance = Infinity
        this.stuck = 0
        if (!this.route.length) this.stop()
      } else {
        if (d < this.lastDistance - 0.07) {
          this.lastDistance = d
          this.stuck = 0
        } else this.stuck += dt
        if (this.stuck > 1.38) {
          const end = this.route[this.route.length - 1]
          if (++this.retries > 1 || (this.route = planRoute(g, end)).length === 0) this.stop()
          this.stuck = 0
          this.lastDistance = Infinity
        }
      }
      if (this.route.length) {
        const next = this.route[0]
        this.direction = angle(p, next)
        this.strength = clamp((dist(p, next) * 3) / specs[p.model].speed, 0.13, 0.91)
      }
    }
    if (this.strength && this.direction !== undefined) {
      const error = Math.abs(delta(p.yaw, this.direction))
      if (
        this.reverse === undefined ||
        (this.previous !== undefined && Math.abs(delta(this.previous, this.direction)) > 1.85)
      )
        this.reverse = error > 2.04
      this.previous = this.direction
      this.order = {
        heading: this.direction,
        strength: this.strength,
        reverse: this.reverse,
        precision: this.precision,
      }
      return this.order
    }
    this.order = undefined
    if (this.braking && Math.abs(p.speed) > 0.001)
      return { heading: p.yaw, strength: 0, reverse: false, precision: true }
    this.braking = false
    return undefined
  }
}
