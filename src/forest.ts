import { Batch, tint, type V } from './mesh.ts'
import { stoneWall, lorry, ruin, crossings } from './scenery.ts'
import { height, mainRoad, randomizer, road, bank } from './data.ts'
import type { Kind } from './world.ts'
const tau = Math.PI * 2
const wood = 0x644630,
  cut = 0xc1975c
const cones = [0x38633a, 0x365c36, 0x4d722e, 0x26513a]
const leaves = [0x81962c, 0xc88427, 0x577b24, 0x9aab35]
function pine(b: Batch, id: number) {
  const rnd = randomizer(id * 31 + 55),
    h = 10.4 + rnd() * 1.9,
    c = cones[id]
  b.cyl(wood, 0, h * 0.445, 0, 0.36, h * 0.91, 8, 0, 0, 0.23)
  for (let i = 0; i < 7; i++) {
    const a = (tau * i) / 7
    b.beam(wood, [0, 0.72, 0], [0.74 * Math.cos(a), 0.03, 0.74 * Math.sin(a)], 0.169, 0.072, 5)
  }
  const pt = (y: number, r: number, a: number): V => [Math.sin(a) * r, y, Math.cos(a) * r]
  // Downward swept outer boughs with overlapping notched layers and bright new growth.
  for (let layer = 0; layer < 10; layer++) {
    const p = layer / 10,
      y = h * (0.19 + 0.77 * p),
      w = (2.28 - (0.24 * id) / 3) * (1 - p * 0.85)
    const n = layer < 6 ? 10 : 7,
      base = rnd() * tau,
      light = 0.66 + p * 0.74
    for (let j = 0; j < n; j++) {
      const a = base + (j * tau) / n,
        r = w * (0.82 + rnd() * 0.38),
        dy = (rnd() - 0.5) * 0.82
      const from: V = [0, y + 1.16, 0],
        l = pt(y + dy * 0.6, w * 0.59, a - 4 / n),
        m = pt(y + dy + 0.16, r * 0.8, a),
        right = pt(y + dy * 0.6, w * 0.59, a + 4 / n)
      const tone = 0.77 + rnd() * 0.36
      b.tri(from, l, m, tint(c, light * tone))
      b.tri(from, m, right, tint(c, light * tone * 0.87))
      b.tri([0, y - 0.08, 0], l, right, tint(c, light * 0.49))
      for (const q of [-1, 0, 1]) {
        const angle = a + (q * 2.52) / n,
          outer = pt(y + dy - 0.46 + rnd() * 0.37, r * (q === 0 ? 1.13 : 0.94), angle)
        const v = pt(y + dy * 0.72 + 0.58, r * 0.44, angle)
        const u = pt(y + dy * 0.89, r * 0.83, angle + 1.81 / n),
          f = pt(y + dy * 0.89, r * 0.83, angle - 1.81 / n)
        b.tri(v, f, outer, tint(c, light * tone * (0.84 + rnd() * 0.38)))
        b.tri(v, outer, u, tint(c, light * tone * (0.8 + rnd() * 0.42)))
      }
    }
  }
  b.cyl(tint(c, 1.31), 0, h - 0.72, 0, 0.43, 1.92, 7, 0, 0, 0)
}
function oak(b: Batch, id: number) {
  const rnd = randomizer(31 * id + 12)
  b.cyl(wood, 0, 2.44, 0, 0.46, 5.32, 8, 0, -0.066, 0.58)
  for (let j = 0; j < 9; j++) {
    const a = j * 2.4,
      r = 1.2 + rnd() * 1.29,
      x = Math.sin(a) * r,
      z = Math.cos(a) * r,
      y = 4.6 + rnd() * 2
    b.beam(wood, [0, 2 + rnd() * 1.3, 0], [x, y, z], 0.207, 0.069)
    b.rock(tint(leaves[id], 0.55 + rnd() * 0.46), x, y, z, 1.46, 1.24, 1.52, a, 0, 0.38)
    for (let i = 0; i < 6; i++) {
      const f = rnd() * tau,
        d = rnd() * 1.49,
        dy = rnd() * 2.08 - 0.63
      b.rock(
        tint(leaves[id], 0.78 + dy * 0.3 + rnd() * 0.33),
        x + Math.cos(f) * d,
        y + dy,
        z + Math.sin(f) * d,
        0.91,
        0.949,
        0.93,
        f,
        a
      )
    }
  }
  b.rock(tint(leaves[id], 1.45), 0, 7.07, 0, 2.23, 1.77, 2.34, 0.03, 0.8, 0, 1)
}
function bush(b: Batch, id: number) {
  const rnd = randomizer(74 * id + 11),
    c = [0x748735, 0x587028, 0xb17724, 0x536e21][id]
  for (let j = 0; j < 16; j++) {
    const a = j * 2.39,
      w = rnd() * 0.92,
      x = Math.sin(a) * w,
      z = Math.cos(a) * w,
      y = 1.05 - w * 0.67
    b.rock(tint(c, 0.36 + y * 0.67 + rnd() * 0.5), x, y * 0.75, z, 0.49, 0.41 + rnd() * 0.43, 0.56, a, 0, 0)
    for (let i = 0; i < 10; i++) {
      const f = a + rnd() * 3,
        r = 0.27 + rnd() * 0.38,
        dx = x + Math.cos(f) * r,
        dz = z + Math.sin(f) * r
      b.tri(
        [x, y * 0.74, z],
        [dx, y + rnd() * 0.565, dz],
        [dx - 0.2 * Math.sin(f), y * 0.8, dz + 0.2 * Math.cos(f)],
        tint(c, 1 + rnd() * 0.42)
      )
    }
  }
}
function cabin(b: Batch, id: number) {
  const facade = id === 2 ? 0xb7a988 : 0xd9c59e,
    slate = id === 1 ? 0x88422a : 0x43474a
  b.box(0x706c59, 0, -0.44, 0, 6.78, 3.19, 5.36)
  b.box(facade, 0, 2.01, 0, 6.5, 3.62, 5)
  for (const a of [-1, 1]) {
    b.tri([a * 3.25, 3.8, -2.5], [a * 3.25, 3.8, 2.5], [a * 3.25, 6.13, 0], facade)
    for (let k = 0; k < 12; k++) {
      const r = k * 0.251
      b.box(tint(slate, k % 2 ? 1.06 : 0.95), 0, 6.16 - r * 0.907, a * r, 7.29, 0.166, 0.439, 0.747 * a)
    }
    b.box(wood, 0, 3.6, a * 2.93, 7.4, 0.232, 0.166)
    for (const x of [-2.05, 2.05]) {
      b.box(wood, x, 2.33, a * 2.535, 1.13, 1.47, 0.117)
      b.box(0x283637, x, 2.33, a * 2.612, 0.952, 1.272, 0.07)
      b.box(0xb1a88e, x, 2.33, a * 2.665, 0.06, 1.281, 0.071)
      b.box(0xb1a88e, x, 2.33, a * 2.665, 0.976, 0.05, 0.071)
      for (const j of [-1, 1]) b.box(0x475540, x + j * 0.831, 2.33, a * 2.561, 0.43, 1.413, 0.08)
    }
    b.box(wood, 0, 1.52, 2.534 * a, 1.38, 2.63, 0.18)
    for (let i = 0; i < 6; i++) b.box(0x554227, i * 0.196 - 0.499, 1.575, 2.64 * a, 0.178, 2.414, 0.103)
    b.box(wood, a * 3.277, 2.24, 0, 0.14, 3.61, 0.19)
    b.box(0x373734, a * 3.266, 4.49, 0, 0.149, 0.862, 0.804)
  }
  b.box(0x944f35, 2.21, 5.9, -0.68, 0.711, 2.511, 0.82)
  b.box(0x625045, 2.21, 7.19, -0.68, 0.891, 0.229, 0.93)
}
// Match the full trees' height, palette and silhouette with fewer boughs and
// leaf clusters for the far side of the road and distant shadow casters.
function distantPlant(kind: Kind, id: number) {
  const b = new Batch(),
    rnd = randomizer(id * 31 + 55)
  if (kind === 'pine') {
    const h = 10.4 + rnd() * 1.9
    b.cyl(wood, 0, h * 0.36, 0, 0.31, h * 0.75, 6, 0, 0, 0.4)
    for (let i = 0; i < 7; i++) {
      const r = 2.13 - i * 0.271,
        y = h * (0.163 + i * 0.104)
      const tip: V = [0, y + (i === 6 ? 2.75 : 3.52), 0]
      for (let k = 0; k < 9; k++) {
        const a = (k * tau) / 9 + i * 2.57
        const outer = (a: number, dh: number): V => [r * Math.sin(a), y + dh, r * Math.cos(a)]
        const left = outer(a, 0.44),
          center = outer(a + tau / 18, -0.23 * rnd()),
          right = outer(a + tau / 9, 0.44)
        const c = tint(cones[id], (0.61 + i * 0.113) * (0.77 + rnd() * 0.45))
        b.tri(tip, left, center, c)
        b.tri(tip, center, right, tint(c, 0.88))
      }
    }
  } else if (kind === 'oak') {
    b.cyl(wood, 0, 2.52, 0, 0.47, 5.36, 6, 0, -0.064, 0.54)
    for (let i = 0; i < 9; i++) {
      const a = 2.4 * i,
        r = 1.69 + rnd() * 0.51
      b.rock(
        tint(leaves[id], 0.68 + rnd() * 0.52),
        Math.sin(a) * r,
        5.05 + rnd() * 1.47,
        Math.cos(a) * r,
        1.88,
        1.72,
        1.86,
        a,
        0.23
      )
    }
    b.rock(tint(leaves[id], 1.36), 0, 7.08, 0, 2.29, 1.79, 2.38, 0.03, 0.8)
  } else {
    const c = [0x748735, 0x587028, 0xb17724, 0x536e21][id]
    b.rock(c, 0, 0.59, 0, 1.23, 0.91, 1.24, 0.09)
    b.rock(tint(c, 1.12), 0.33, 0.94, 0.17, 0.85, 0.68, 0.76, 0.11, 0.05)
  }
  return b.geo()
}
export function propGeometry(kind: Kind, id: number, distant = false) {
  if (distant) return distantPlant(kind, id)
  const b = new Batch()
  switch (kind) {
    case 'ruin':
      ruin(b)
      break
    case 'truck':
      lorry(b)
      break
    case 'wall':
      stoneWall(b)
      break
    case 'pine':
      pine(b, id)
      break
    case 'oak':
      oak(b, id)
      break
    case 'bush':
      bush(b, id)
      break
    case 'rock':
      b.rock([0x777567, 0x7f7965, 0x5c6656, 0x747068][id], 0, 0.28, 0, 1.32, 1.12, 1.06, id, 0.15, 0.4)
      b.rock(0x636458, 0.619, 0.18, 0.52, 0.787, 0.673, 0.86, 1.1)
      b.rock(0x657035, -0.36, 0.807, 0.15, 0.78, 0.39, 0.69)
      break
    case 'cabin':
      cabin(b, id)
      break
    case 'logs':
      for (let i = 0; i < 4; i++)
        for (let j = 0; j < 4 - i; j++) {
          const x = (j + i * 0.5 - 1.5) * 0.553,
            y = 0.297 + i * 0.488,
            z = 0.11 * Math.sin(i * 3 + j),
            len = 4 + 0.17 * Math.cos(j * 2 + i)
          b.cyl(tint(wood, 1 + 0.12 * j), x, y, z, 0.284, len, 10, Math.PI / 2)
          for (const a of [-1, 1]) {
            b.cyl(cut, x, y, z + a * len * 0.5, 0.228, 0.026, 10, Math.PI / 2)
            b.cyl(0x9c7547, x, y, z + a * (len * 0.5 + 0.013), 0.135, 0.024, 9, Math.PI / 2)
          }
        }
      break
    case 'hedgehog':
      for (const [rx, rz] of [
        [0, 0.79],
        [0, -0.79],
        [1.57, 0],
      ]) {
        b.box(0x383b37, 0, 0.91, 0, 0.193, 2.48, 0.217, rx, 0, rz)
        b.box(0x52504a, 0, 0.91, 0, 0.279, 2.51, 0.079, rx, 0, rz)
      }
      b.cyl(0x736756, 0, 0.9, 0, 0.122, 0.465, 8, Math.PI / 2)
      break
    case 'post':
      b.cyl(wood, 0, 3.2, 0, 0.124, 6.6, 8, 0, 0, 0.74)
      for (const y of [5.63, 6.11]) {
        b.box(0x57402b, 0, y, 0, 1.81, 0.121, 0.141)
        for (const x of [-0.72, 0.72]) b.cyl(0xb7bbae, x, y + 0.141, 0, 0.076, 0.181, 7)
      }
  }
  return b.geo()
}
export function flourish() {
  const b = new Batch(),
    rnd = randomizer(99)
  for (const [start, end, side] of [
    [30, 38, -1],
    [41, 49, -1],
    [21, 29, 1],
    [14, 19, -1],
    [-4, 3, 1],
    [-18, -9, -1],
    [-46, -31, -1],
  ]) {
    for (let z = start; z <= end; z += 2) {
      const x = mainRoad(z) + side * 4.32,
        y = height(x, z)
      b.box(wood, x, y + 0.561, z, 0.173, 1.378, 0.178, 0.063 * rnd(), 0, 0.11 * side)
      b.box(cut, x, y + 1.246, z, 0.171, 0.035, 0.179)
      if (z + 2 <= end)
        for (const dy of [0.45, 0.932]) {
          const x2 = mainRoad(z + 2) + side * 4.32
          b.beam(0x906743, [x, y + dy, z], [x2, height(x2, z + 2) + dy, z + 2], 0.093, 0.103, 5)
        }
    }
  }
  crossings(b)
  // Belgian road signs at the first bend.
  const x = -3.98,
    z = 32.2,
    y = height(x, z)
  b.box(wood, x, y + 1.389, z, 0.142, 2.78, 0.147)
  for (const a of [-1, 1]) {
    const h = y + 2.131 + a * 0.254
    b.box(0xcbb890, x, h, z + 0.115, 1.819, 0.417, 0.124, 0, 0, a * 0.064)
    b.tri(
      [x + a * 0.87, h + 0.267, z + 0.175],
      [x + a * 0.87, h - 0.151, z + 0.175],
      [x + a * 1.141, h + 0.068, z + 0.175],
      0xcbb890
    )
    const font: Record<string, string> = {
      A: '010101111101101',
      B: '110101110101110',
      E: '111100110100111',
      G: '011100101101011',
      L: '100100100100111',
      N: '101111111111101',
      O: '111101101101111',
      R: '110101110101101',
      S: '111100111001111',
      T: '111010010010010',
    }
    const name = a === 1 ? 'BASTOGNE' : 'ARLON'
    Array.from(name).forEach((letter, j) => {
      for (let k = 0; k < 15; k++)
        if (font[letter][k] === '1') {
          const dx = (j * 4 - name.length * 2 + 1 + (k % 3)) * 0.048
          b.box(
            0x383320,
            x + dx,
            h + (2 - Math.floor(k / 3)) * 0.055 + dx * a * 0.064,
            z + 0.181,
            0.048,
            0.055,
            0.012,
            0,
            0,
            a * 0.064
          )
        }
    })
  }
  // Weathered boundary stakes at the edge of the patrol zone.
  for (let n = -58; n <= 58; n += 4)
    for (const a of [-60, 60]) {
      for (const [x, z] of [
        [n, a],
        [a, n],
      ]) {
        const y = height(x, z)
        b.cyl(wood, x, y + 0.59, z, 0.087, 1.32, 7)
        b.cyl(0xf1d591, x, y + 1.14, z, 0.092, 0.19, 7)
        b.cyl(0xa7351d, x, y + 0.95, z, 0.092, 0.19, 7)
      }
    }
  return b
}
export function groundChunk(cx: number, cz: number, detail = true) {
  const rnd = randomizer((cx + 112) * 2121 + cz + 65),
    b = new Batch()
  for (let i = 0; i < (detail ? 890 : 496); i++) {
    const x = cx + rnd() * 16,
      z = cz + rnd() * 16,
      d = road(x, z),
      y = height(x, z)
    if (bank(x, z) < 2.38) continue
    if (d < 3.54 + rnd() * 0.39) {
      if (rnd() < 0.38) {
        const r = 0.019 + rnd() ** 3 * 0.091,
          c = rnd() < 0.32 ? 0xa49174 : 0x755e46
        b.tri([x - r, y + 0.034, z], [x + 0.037, y + 0.037 + r * 0.49, z - r], [x + r, y + 0.039, z + r], c)
      }
      continue
    }
    const tone = rnd(),
      r = 0.113 + rnd() ** 2 * 0.379,
      h = r * 0.66
    if (tone < 0.141) {
      b.rock(tone < 0.08 ? 0x817e65 : 0x615c48, x, y + 0.022, z, r * 0.63, h * 0.59, r * 0.46, 0.52, x)
      continue
    }
    if (tone < 0.332) {
      for (let j = 0; j < 6; j++) {
        const u = x + rnd(),
          v = z + rnd(),
          w = 0.044 + rnd() * 0.091,
          t = height(u, v) + 0.043
        b.tri(
          [u, t, v],
          [u + w, t + 0.014, v - 0.043],
          [u + w * 0.655, t, v + w],
          rnd() < 0.5 ? 0xc28c32 : 0x99652c
        )
      }
      continue
    }
    const c = [0x92a12f, 0x7c922c, 0x9b9d3c, 0x637c25, 0xb8ab46, 0x789037][Math.floor(6 * rnd())]
    const flowers = tone > 0.946
    for (let j = 0; j < 8; j++) {
      const a = rnd() * tau,
        dx = Math.sin(a) * r,
        dz = Math.cos(a) * r,
        u = x + dx * 0.47,
        v = z + dz * 0.47,
        t = y + h * (0.6 + rnd())
      b.tri(
        [u - 0.055, y - 0.011, v - 0.024],
        [u + 0.064, y - 0.014, v + 0.036],
        [x + dx, t, z + dz],
        tint(c, 0.72 + rnd() * 0.57)
      )
      if (flowers && j % 2 === 0)
        b.tri(
          [x + dx - 0.052, t, z + dz],
          [x + dx + 0.062, t, z + dz],
          [x + dx, t + 0.081, z + dz + 0.034],
          tone > 0.979 ? 0xffda57 : 0xece5ab
        )
    }
  }
  return b.geo()
}
