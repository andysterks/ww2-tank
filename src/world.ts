import { bank, randomizer, dist, road, spawn, origin, mainRoad, type Point } from './data.ts'
export type Kind =
  | 'pine'
  | 'oak'
  | 'bush'
  | 'rock'
  | 'cabin'
  | 'logs'
  | 'hedgehog'
  | 'post'
  | 'truck'
  | 'wall'
  | 'ruin'
  | 'wreck'
export interface Prop extends Point {
  kind: Kind
  scale: number
  yaw: number
  radius: number
  variant: number
  broken: boolean
  hits?: number
  fallen?: number
}
export const soft = (p: Prop) =>
  p.kind === 'bush' || p.kind === 'pine' || p.kind === 'oak' || p.kind === 'post'
export const forest = () => {
  const rnd = randomizer(841214)
  const all: Prop[] = []
  const add = (
    kind: Kind,
    x: number,
    z: number,
    scale: number,
    radius: number,
    yaw = rnd() * 6.28,
    variant = Math.floor(rnd() * 4)
  ) => {
    all.push({ kind, x, z, scale, radius, yaw, variant, broken: false })
  }
  for (const [x, z, yaw] of [
    [-14.4, 12.95, 0.32],
    [17, 1, -0.19],
    [-17, -12, 0.12],
    [15, -36, -0.2],
    [-43, -16, 0.26],
    [42, -22, 1.3],
  ]) {
    add('cabin', x, z, 1, 3.7, yaw)
  }
  for (const [x, z, rot] of [
    [-5.9, 39.5, 0.1],
    [6.3, 25, 1.25],
    [-22, 12, 1.48],
    [23, -11, 0.4],
    [8, -39, 1.5],
    [-37, -12, 0.38],
  ])
    add('logs', x, z, 1, 1.61, rot)
  for (const [x, z] of [
    [4.2, 32.3],
    [-4.5, 22],
    [13, 17],
    [-18, 1],
    [-16, -21],
    [25, -21],
    [3, -37],
    [-4, -39],
    [7, -17],
  ])
    add('hedgehog', x, z, 1, 0.86)
  for (const z of [35, 51, 19, -8, -38]) add('post', mainRoad(z) + 4.85, z, 1, 0.26, 0)
  add('pine', -8.7, 34.5, 1.07, 1.03)
  add('pine', 8.3, 36.7, 0.89, 0.91)
  add('oak', -8.4, 27.8, 0.86, 1.05)
  add('bush', -4.35, 35, 0.9, 1)
  add('bush', 5.65, 39.6, 1.14, 1.22)
  for (let i = 0; i < 4900; i++) {
    const x = rnd() * 157 - 78.5,
      z = rnd() * 157 - 78.5,
      p = { x, z }
    const margin = road(x, z)
    if (margin < 5.6 + rnd() * 1.9 || spawn.some(([, sx, sz]) => dist(p, { x: sx, z: sz }) < 5)) continue
    const s = 0.53 + rnd() * 0.78
    if (all.some((o) => dist(o, p) < o.radius + 1.62 * s + 0.33)) continue
    if (dist(p, origin) < 9 && z > 41 && x > 0) continue
    const kind = rnd() < 0.78 ? 'pine' : 'oak'
    add(kind, x, z, s, (kind === 'pine' ? 0.92 : 1.17) * s)
  }
  for (let i = 0; i < 1770; i++) {
    const x = rnd() * 141 - 70.5,
      z = rnd() * 141 - 70.5,
      p = { x, z }
    if (
      road(x, z) < 4.2 ||
      all.some((o) => dist(o, p) < o.radius + 0.82) ||
      spawn.some(([, sx, sz]) => dist(p, { x: sx, z: sz }) < 3.8)
    )
      continue
    const s = 0.52 + rnd() * 0.87
    if (rnd() < 0.27) add('rock', x, z, s, 1.15 * s)
    else add('bush', x, z, s, 1.03 * s)
  }
  // Keep the ford clear of trees. The banks and old field boundaries frame the crossings.
  const kept = all.filter((o) => o.kind === 'cabin' || o.kind === 'post' || bank(o.x, o.z) > 2.18)
  const scenery: [Kind, number, number, number, number][] = [
    ['truck', -5.32, 29.4, -0.38, 1.78],
    ['truck', 18.9, -25.4, 0.45, 1.78],
    ['wall', 7.25, 12.05, 0.18, 1.08],
    ['wall', 11.37, 12.81, -0.27, 1.14],
    ['wall', -27.4, -17.96, 0.48, 1.08],
    ['wall', -32.26, -18.55, -0.29, 1.12],
    ['ruin', -10.06, -46.45, 0.1, 3.31],
    ['cabin', 11, -50.5, -0.38, 3.7],
    ['ruin', 9.9, 27.6, -0.36, 3.35],
  ]
  for (const [kind, x, z, yaw, radius] of scenery) {
    for (let i = kept.length - 1; i >= 0; i--)
      if (dist(kept[i], { x, z }) < kept[i].radius + radius) kept.splice(i, 1)
    kept.push({ kind, x, z, yaw, radius, scale: 1, variant: 0, broken: false })
  }
  // Preserve a passing lane for the widest hull when the scout is knocked
  // out in the road. Leave the first crossing open to tap-to-drive.
  return kept.filter((o) => !(o.kind === 'rock' && o.x > 1 && o.x < 6.7 && o.z > 26 && o.z < 32))
}
// Generation checks every candidate against its neighbors. Reuse the untouched
// layout when creating a new room, but keep destructible cover private to it.
let layout: Prop[] | undefined
export class PropGrid {
  items = (layout ??= forest()).map((o) => ({ ...o }))
  readonly initialCount = this.items.length
  cells = new Map<number, Prop[]>()
  constructor() {
    for (const p of this.items) this.index(p)
  }
  index(p: Prop) {
    const key = Math.floor(p.x / 8) * 100 + Math.floor(p.z / 8)
    if (!this.cells.has(key)) this.cells.set(key, [])
    this.cells.get(key)!.push(p)
  }
  near(p: Point, d = 6) {
    const result: Prop[] = []
    for (let x = Math.floor((p.x - d) / 8); x <= Math.floor((p.x + d) / 8); x++)
      for (let z = Math.floor((p.z - d) / 8); z <= Math.floor((p.z + d) / 8); z++) {
        const group = this.cells.get(x * 100 + z)
        if (group) result.push(...group)
      }
    return result
  }
}
