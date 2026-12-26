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
// Same drivetrain for the keyboard, route planner, touch and crew driver.
// Values are game tuning in m/s and m/s². Reverse is a separate low gear.
export const transmission = {
  stuart: { reverse: 2.55, pull: 2.82, brake: 4.9, steerTime: 0.19 },
  sherman: { reverse: 1.55, pull: 1.98, brake: 3.85, steerTime: 0.25 },
  jumbo: { reverse: 1.32, pull: 1.54, brake: 3.3, steerTime: 0.31 },
  luchs: { reverse: 2.5, pull: 2.8, brake: 4.7, steerTime: 0.21 },
  panzer: { reverse: 1.9, pull: 2.04, brake: 4.1, steerTime: 0.24 },
  panther: { reverse: 1.45, pull: 1.88, brake: 3.8, steerTime: 0.28 },
  tiger: { reverse: 1.65, pull: 1.51, brake: 3.55, steerTime: 0.31 },
}
export function trackStep(p: Unit, throttle: number, steer: number, dt: number, traction = 1) {
  if (!traction || p.faults.track) {
    p.speed = p.yawRate = 0
    return
  }
  const s = specs[p.model],
    gearbox = transmission[p.model as keyof typeof transmission]
  const fraction = clamp(Math.abs(p.speed) / s.speed)
  // Braking one track scrubs speed. A fast tank carves a wider arc and the
  // steering levers take time to bite. A slow assisted pivot keeps the
  // tap-to-drive planner usable in the compressed gaps between trees.
  const grip = Math.sqrt(traction)
  const limit = s.turn * (1 - 0.54 * fraction) * grip
  const change = ((s.turn * dt) / gearbox.steerTime) * (steer ? 1 : 1.8)
  p.yawRate += clamp(limit * steer - p.yawRate, -change, change)
  p.yaw += p.yawRate * dt
  const top = throttle < 0 ? gearbox.reverse : s.speed
  const target = top * throttle * traction * (1 - 0.39 * Math.abs(steer))
  const reverse = p.speed * target < 0
  const braking = reverse || Math.abs(target) < Math.abs(p.speed)
  const force = braking
    ? gearbox.brake * (0.68 + grip * 0.32)
    : gearbox.pull * grip * (1 - fraction * 0.47) * (throttle < 0 ? 0.75 : 1)
  // Come to rest before engaging the opposite gear.
  p.speed += clamp((reverse ? 0 : target) - p.speed, -dt * force, dt * force)
}

export function driveAxes(p: Unit, order: DriveOrder) {
  const turn = delta(p.yaw, order.heading + (order.reverse ? Math.PI : 0))
  const error = Math.abs(turn)
  const exact = order.precision
  const steer = order.strength ? clamp((turn - p.yawRate * 0.105) / (exact ? 0.115 : 0.23), -1, 1) : 0
  const alignment = exact ? clamp(1 - (error / 0.61) ** 2) : clamp(1 - (1 - Math.cos(error)) * 1.4)
  return { throttle: order.strength * alignment * (order.reverse ? -1 : 1), steer }
}
export function driveStep(p: Unit, order: DriveOrder, dt: number, traction = 1) {
  const { throttle, steer } = driveAxes(p, order)
  trackStep(p, throttle, steer, dt, traction)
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
      const through = clamp(0.5 + Math.abs(p.speed) * 0.31, 0.56, 1.45)
      if (d < (this.route.length === 1 ? 0.34 : through)) {
        this.route.shift()
        this.lastDistance = Infinity
        this.stuck = 0
        if (!this.route.length) this.stop()
      } else {
        if (d < this.lastDistance - 0.07 || Math.abs(p.yawRate) > 0.045) {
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
        // Brake before each obstacle or stop, with a little allowance for
        // snapshot latency. Tight corners are taken in low gear.
        const box = transmission[p.model as keyof typeof transmission]
        const gap = Math.max(0, dist(p, next) - (this.route.length === 1 ? 0.27 : 0.46))
        const gearing = this.reverse ? box.reverse : specs[p.model].speed
        const corner = this.route[1]
        const bend = corner ? Math.abs(delta(this.direction, angle(next, corner))) : 0
        const rolling = corner ? Math.min(3.7, (1.3 * specs[p.model].turn) / Math.max(0.12, bend)) : 0
        const stopSpeed = Math.sqrt(rolling ** 2 + 2 * box.brake * gap * 0.77)
        this.strength = clamp(stopSpeed / gearing, 0.11, 0.94)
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
    if (this.braking && (Math.abs(p.speed) > 0.001 || Math.abs(p.yawRate) > 0.001))
      return { heading: p.yaw, strength: 0, reverse: false, precision: true }
    this.braking = false
    return undefined
  }
}
