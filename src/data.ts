export type Allied = 'stuart' | 'sherman' | 'jumbo'
export type Axis = 'luchs' | 'panzer' | 'panther' | 'tiger' | 'pak' | 'squad'
export type Model = Allied | Axis
export type Ammo = 'AP' | 'HE'
export interface Spec {
  name: string
  role: string
  gun: string
  width: number
  length: number
  hull: number[]
  slope: number[]
  turret: number[]
  turretSlope?: number[]
  speed: number
  turn: number
  hp: number
  reload: number
  power: number
  pen: number
}
// Upper hull and turret plates, front / side / rear in mm. Slope is measured from vertical.
// Allied speed in m/s is the patrol limit on these short forest roads. The turn
// rate in rad/s is the limit in low gear. They are not road-test maxima.
export const specs: Record<Model, Spec> = {
  stuart: {
    name: 'M5A1 Stuart',
    role: 'Light',
    gun: '37 mm M6',
    width: 2.25,
    length: 4.4,
    hull: [29, 29, 25],
    slope: [48, 0, 49],
    turret: [44, 32, 32],
    turretSlope: [10, 0, 0],
    speed: 7.8,
    turn: 0.85,
    hp: 90,
    reload: 2.6,
    power: 53,
    pen: 86,
  },
  sherman: {
    name: 'M4A3 Sherman',
    role: 'Medium',
    gun: '75 mm M3',
    width: 2.85,
    length: 5.85,
    hull: [64, 38, 38],
    slope: [47, 0, 10],
    turret: [76, 51, 51],
    turretSlope: [30, 5, 0],
    speed: 6,
    turn: 0.61,
    hp: 130,
    reload: 3.8,
    power: 86,
    pen: 112,
  },
  jumbo: {
    name: 'Sherman Jumbo',
    role: 'Heavy',
    gun: '75 mm M3',
    width: 3,
    length: 5.95,
    hull: [102, 76, 38],
    slope: [47, 0, 10],
    turret: [152, 152, 152],
    turretSlope: [12, 6, 2],
    speed: 4.8,
    turn: 0.47,
    hp: 180,
    reload: 4.1,
    power: 86,
    pen: 112,
  },
  luchs: {
    name: 'Panzer II Luchs',
    role: 'Light',
    gun: '20 mm',
    width: 2.48,
    length: 4.63,
    hull: [30, 20, 20],
    slope: [10, 0, 15],
    turret: [30, 20, 20],
    speed: 5.2,
    turn: 0.86,
    hp: 50,
    reload: 2.65,
    power: 12,
    pen: 43,
  },
  panzer: {
    name: 'Panzer IV H',
    role: 'Medium',
    gun: '75 mm',
    width: 2.9,
    length: 5.92,
    hull: [80, 30, 20],
    slope: [10, 0, 10],
    turret: [50, 30, 30],
    speed: 3.8,
    turn: 0.63,
    hp: 108,
    reload: 4.0,
    power: 34,
    pen: 122,
  },
  panther: {
    name: 'Panther G',
    role: 'Medium',
    gun: '75 mm',
    width: 3.27,
    length: 6.87,
    hull: [80, 50, 40],
    slope: [55, 29, 30],
    turret: [100, 45, 45],
    speed: 4.1,
    turn: 0.57,
    hp: 137,
    reload: 4.3,
    power: 44,
    pen: 155,
  },
  tiger: {
    name: 'Tiger I',
    role: 'Heavy',
    gun: '88 mm',
    width: 3.56,
    length: 6.32,
    hull: [100, 80, 80],
    slope: [10, 0, 9],
    turret: [100, 80, 80],
    speed: 3.05,
    turn: 0.46,
    hp: 164,
    reload: 5.2,
    power: 57,
    pen: 156,
  },
  pak: {
    name: 'PaK 43 · 88 mm',
    role: 'Anti-tank gun',
    gun: '88 mm',
    width: 3,
    length: 3,
    hull: [10, 5, 5],
    slope: [0, 0, 0],
    turret: [10, 5, 5],
    speed: 0,
    turn: 0,
    hp: 48,
    reload: 5.6,
    power: 104,
    pen: 210,
  },
  squad: {
    name: 'Panzerschreck',
    role: 'Rocket team',
    gun: '88 mm',
    width: 2,
    length: 1.2,
    hull: [0, 0, 0],
    slope: [0, 0, 0],
    turret: [0, 0, 0],
    speed: 3.55,
    turn: 3.4,
    hp: 26,
    reload: 5.4,
    power: 31,
    pen: 175,
  },
}
export const roster: Allied[] = ['stuart', 'sherman', 'jumbo']
export const spawn: [Axis, number, number, number][] = [
  ['luchs', 0.1, 27, -2.14],
  ['squad', 7, 10, 2.94],
  ['panzer', -23, 5, 2.13],
  ['pak', 31, -3, 3.47],
  ['squad', -29, -20, 2.75],
  ['panther', -1, -22, 1.85],
  ['pak', 26, -29, 3.82],
  ['tiger', 1, -45, 2.14],
]
export interface Point {
  x: number
  z: number
}
export const clamp = (n: number, a = 0, b = 1) => Math.max(a, Math.min(b, n))
export const dist = (a: Point, b: Point) => Math.hypot(a.x - b.x, a.z - b.z)
export const angle = (a: Point, b: Point) => Math.atan2(b.x - a.x, a.z - b.z)
export const delta = (a: number, b: number) => Math.atan2(Math.sin(b - a), Math.cos(b - a))
export const offset = (a: Point, yaw: number, d: number) => ({
  x: a.x + Math.sin(yaw) * d,
  z: a.z - Math.cos(yaw) * d,
})
export const origin = { x: 0, z: 43 }
export const formation = [origin, { x: 4, z: 43 }, { x: -2.5, z: 49.8 }, { x: 2, z: 49.8 }]
// Extra patrols guard the flanking roads. The opening scout stays the same.
export const reinforcements: typeof spawn = [
  ['panzer', 30, -16, 3.1],
  ['squad', -29, 0, 2.96],
  ['panther', -22, -21, 2.74],
  ['squad', 15, 13, -1.44],
  ['luchs', 12, -28, -1.8],
  ['panzer', -29, 7, 1.47],
]
export function randomizer(seed: number) {
  return () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0
    return seed / 4294967296
  }
}
export const size = 176
export const bounds = 59
export const sight = 36
// Distances from an HE impact. The outer ring can pin a squad without injury.
export const blast = { lethal: 4.6, injury: 5.8, suppression: 9, foliage: 4.6, structures: 3.4 }
export const mainRoad = (z: number) => -3 * Math.sin((43 - z) * 0.119) + 4 * Math.sin((43 - z) * 0.064)
export const southRoad = (x: number) => 9 + 4 * Math.sin(x * 0.079)
export const northRoad = (x: number) => -26 - 4 * Math.sin(x * 0.077)
export const westRoad = (z: number) => -29 + 3 * Math.sin(z * 0.113)
export const eastRoad = (z: number) => 31 + 2 * Math.sin(z * 0.128)
export function road(x: number, z: number) {
  return Math.min(
    Math.abs(x - mainRoad(z)),
    Math.abs(z - southRoad(x)) + 0.5,
    Math.abs(z - northRoad(x)) + 0.6,
    Math.max(
      Math.min(Math.abs(x - westRoad(z)), Math.abs(x - eastRoad(z))) + 1,
      z - southRoad(x),
      northRoad(x) - z
    )
  )
}
// The simulation, ground shader, tank suspension and bridges share one elevation model.
export const creek = (x: number) => 19.7 + 1.55 * Math.sin((x - 1) * 0.21) - 0.46 * Math.sin(x * 0.113)
export const bank = (x: number, z: number) => Math.abs(z - creek(x))
export const bridge = (x: number, z: number) => Math.abs(x - 1.25) < 3.62 && Math.abs(z - 19.7) < 4.4
export const pools = [
  [-2.65, 38.4, 1.34, 2.38],
  [2.27, 30.5, 1.04, 1.92],
  [-2.17, 22.1, 0.84, 1.25],
  [7, 14.2, 2.34, 0.92],
  [-24, 7, 2.52, 1.17],
  [-30, -9, 1.2, 2.7],
  [31, 1, 1.51, 2.52],
  [1, -17, 1.12, 2.08],
  [8, -27, 2.47, 1.04],
  [-12, -22.7, 2.18, 1.09],
  [26, -20, 1.43, 1.82],
  [5, -41, 2.38, 1.35],
  [-3.2, 50, 1.03, 2.22],
]
export function wetness(x: number, z: number) {
  if (bridge(x, z)) return 0
  let mud = clamp(1.52 - bank(x, z) * 0.42)
  for (const [px, pz, w, h] of pools) {
    if (Math.abs(x - px) < 2 * w && Math.abs(z - pz) < 2 * h)
      mud = Math.max(mud, clamp(1.3 - ((x - px) / w) ** 2 * 0.58 - ((z - pz) / h) ** 2 * 0.58))
  }
  return mud
}
export function height(x: number, z: number) {
  const woods = clamp((road(x, z) - 3.3) / 9)
  const grade =
    0.36 * Math.sin(z * 0.1) +
    0.26 * Math.sin(0.17 * x + 0.09 * z) +
    0.077 * Math.cos(0.32 * x - 0.23 * z) +
    (0.026 + 0.028 * woods) * Math.sin(x * 1.38 + z * 0.83) * Math.cos(z * 1.1 - x * 0.39) +
    woods * woods * (2.4 + 1.74 * Math.sin(x * 0.22) * Math.cos(z * 0.14))
  const d = bank(x, z)
  if (d > 5.5) return grade
  const t = clamp((d - 1.43) / 4.07),
    rise = t * t * (3 - 2 * t)
  const bed = -0.48 + (0.48 + grade) * rise
  const deck = clamp((4.4 - Math.abs(x - 1.25)) / 0.8) * clamp(5.4 - Math.abs(z - 19.7))
  return bed + deck * (0.368 + 0.041 * Math.cos((z - 19.7) * 0.76) - bed)
}
