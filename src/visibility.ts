import { blast, dist, height, clamp, sight, type Point } from './data.ts'
import type { Battle, Unit } from './sim.ts'

// Swept first contact also works for a shot begun inside an object's footprint.
export function intersection(a: Point, b: Point, r: number, sin: number, cos: number) {
  const x = b.x - a.x,
    z = b.z - a.z
  const along = x * sin - z * cos,
    cross = x * cos + z * sin
  if (Math.abs(cross) > r) return Infinity
  const half = Math.sqrt(Math.max(0, r * r - cross * cross))
  return along + half < 0 ? Infinity : Math.max(0, along - half)
}

export function viewRange(u: Unit) {
  return u.faults.optics ? sight * 0.58 : sight
}

// Test commander-height line of sight. A single thin tree still lets you make
// out the target through branches, even though that tree catches the shell.
export function visible(game: Battle, viewer: Unit, subject: Unit, range: number) {
  const d = dist(viewer, subject)
  if (d > range) return false
  if (d <= 4) return true
  const x = (subject.x - viewer.x) / d,
    z = (subject.z - viewer.z) / d
  const eye = height(viewer.x, viewer.z) + (viewer.model === 'squad' ? 1.3 : 2.34)
  const top = height(subject.x, subject.z) + (subject.squad ? 1.36 - subject.squad.crouch * 0.51 : 2.04)
  for (let t = 1.3; t < d - 1.1; t += 1.15) {
    if (height(viewer.x + x * t, viewer.z + z * t) > eye + ((top - eye) * t) / d) return false
  }
  const flushed = !!subject.squad?.flushed
  const flashed = subject.flash > 0 || flushed
  let concealment = 0
  const mid = { x: (viewer.x + subject.x) * 0.5, z: (viewer.z + subject.z) * 0.5 }
  for (const o of game.props.near(mid, d * 0.5 + 4)) {
    if (o.broken || o.kind === 'post' || o.kind === 'hedgehog' || o.kind === 'logs') continue
    const tree = o.kind === 'pine' || o.kind === 'oak'
    const r = o.radius * (tree ? 1.52 : 1)
    const t = intersection(viewer, o, r, x, -z)
    if (t >= d - subject.radius * 0.65) continue
    if (o.kind === 'cabin' || o.kind === 'ruin' || o.kind === 'truck') return false
    if (subject.squad?.crouch && !flashed && d - t < 2 * r + 2.5) concealment += 0.34 * subject.squad.crouch
    if (o.kind === 'wreck' && t < d - subject.radius) concealment += 0.72
    if (o.kind === 'bush' && !flushed) concealment += 0.24
    if (tree && !flushed) concealment += 0.45
    if (o.kind === 'rock' || o.kind === 'wall') concealment += 0.13 + (subject.squad?.crouch ?? 0) * 0.22
  }
  for (const f of game.smoke) {
    const t = intersection(viewer, f, f.radius, x, -z)
    if (t < d - 0.5 && !(flushed && dist(f, subject) <= blast.suppression))
      concealment += f.life > 1 ? 1.2 : 1.2 * f.life
  }
  if (subject.squad?.crouch && game.craters.some((c) => dist(c, subject) < c.radius))
    concealment += 0.46 * subject.squad.crouch
  const camp = subject.model === 'pak' ? 0.24 : subject.model === 'squad' ? 0.27 : 0.08
  const stopped = Math.abs(subject.speed) < 0.32
  const exposed = flashed ? 0 : stopped ? camp : 0
  const rangeFactor = 1 - exposed - clamp(concealment * (flashed ? 0.27 : stopped ? 0.72 : 0.6), 0, 0.98)
  return d <= Math.max(4.1, range * rangeFactor)
}
