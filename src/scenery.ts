import { Batch, tint } from './mesh.ts'
import { height, randomizer, mainRoad, creek, spawn } from './data.ts'

const bark = 0x574431,
  oak = 0x886144,
  iron = 0x363631,
  slate = 0x424741

export function stoneWall(b: Batch) {
  const r = randomizer(6380)
  for (let row = 0; row < 5; row++) {
    for (let i = -3; i <= 3; i++) {
      const x = i * 0.53 + (row % 2) * 0.15
      if (row > 2 && (i === -2 || i === 3 || (row === 4 && i < -1))) continue
      const c = [0x857c68, 0x776d5d, 0x8d836e, 0x918d7c][Math.floor(r() * 4)]
      b.box(
        tint(c, 0.73 + row * 0.073 + r() * 0.14),
        x,
        0.17 + row * 0.254,
        r() * 0.1,
        0.46 + r() * 0.12,
        0.24 + r() * 0.047,
        0.48 + r() * 0.18,
        0.06 * r(),
        0.19 * r(),
        0.09 * r()
      )
      if (row === 4 && i % 2 === 0) b.rock(0x586131, x, 1.34, 0.15, 0.31, 0.087, 0.2)
    }
  }
  for (let i = 0; i < 13; i++)
    b.rock(tint(0x7b7160, 0.64 + r() * 0.6), r() * 3.9 - 2, 0.18, r() * 1.6 - 0.73, 0.27, 0.19, 0.22, r())
}

// A bombed-out stone farmhouse. One standing gable, open rafters, scattered slates.
export function ruin(b: Batch) {
  const r = randomizer(5754)
  b.box(0x4e4739, 0, -0.87, 0, 6.74, 2.32, 5.06)
  b.box(0x2f2d28, 0, 0.327, 0, 5.98, 0.077, 4.74)
  for (const dir of [-1, 1]) {
    for (let j = 0; j < 10; j++) {
      const x = j * 0.65 - 2.93
      const high = dir < 0 ? 2.86 : 1.22
      const h = j < 2 ? 3.33 : j === 4 || j === 5 ? 0.36 : high * (0.45 + 0.56 * r())
      b.box(tint(0xa19174, 0.86 + r() * 0.25), x, h * 0.5, dir * 2.32, 0.65, h, 0.42)
      if (j % 2 === 0) b.box(0x7e523c, x, h + 0.05, dir * 2.32, 0.33, 0.105, 0.35, 0, 0.16)
    }
    for (let j = -4; j <= 4; j++) {
      const h = dir < 0 ? 5.62 - 0.55 * Math.abs(j) : 0.51 + r() * 1.04
      b.box(tint(0x98886c, 0.86 + r() * 0.23), dir * 3.01, h * 0.5, 0.51 * j, 0.44, h, 0.52)
      if (dir < 0) b.box(slate, -3.01, h, 0.51 * j, 0.51, 0.14, 0.64, Math.sign(j) * 0.72)
    }
    b.beam(bark, [-2.97, 5.94, 0], [-2.97, 3.08, dir * 2.67], 0.16)
    b.beam(iron, [-3.04, 5.68, 0], [-0.22, 2.57, dir * 1.61], 0.125)
  }
  for (let j = 0; j < 5; j++) {
    b.box(tint(slate, 0.83 + r() * 0.3), -2.62, 5.66 - j * 0.47, -j * 0.52, 1.12 + r(), 0.16, 0.8, -0.73)
  }
  b.box(0x744532, -1.91, 3.05, -0.76, 0.76, 6.1, 0.74)
  b.box(iron, -1.91, 6.15, -0.76, 0.89, 0.19, 0.83)
  for (let i = 0; i < 86; i++) {
    const x = r() * 7.57 - 3.8,
      z = r() * 5.87 - 2.97
    b.box(
      [0x7b6a5a, 0x59574e, 0x8f503c, 0x95846c, 0x453e33][i % 5],
      x,
      0.32 + r() * 0.49,
      z,
      0.26 + r() * 0.55,
      0.19 + r() * 0.23,
      0.27 + r() * 0.46,
      r(),
      r() * 3,
      r() * 0.85
    )
  }
  for (let j = 0; j < 7; j++)
    b.box(
      tint(bark, 0.73 + r() * 0.52),
      r() * 4 - 2,
      0.82 + r() * 0.66,
      r() * 3 - 1.5,
      0.17,
      0.15,
      1.7 + 2 * r(),
      r() * 0.77,
      r() * 4
    )
}

export function lorry(b: Batch) {
  const c = 0x666540,
    rust = 0x7a462e,
    tire = 0x24251f
  b.box(iron, 0, 0.68, 0, 1.52, 0.22, 4.52)
  b.box(c, 0, 1.12, -1.72, 1.57, 0.74, 1.56)
  b.box(iron, 0, 1.09, -2.531, 1.28, 0.71, 0.08)
  for (let i = -5; i < 6; i++) b.box(0x85836a, i * 0.11, 1.12, -2.59, 0.042, 0.61, 0.06)
  b.box(rust, 0, 0.635, -2.625, 2.18, 0.23, 0.24, 0, 0.083, -0.065)
  b.box(0x46402f, 0, 1.08, -0.56, 1.97, 0.89, 1.09)
  b.box(0x282d2b, 0, 1.72, -0.55, 1.71, 0.39, 0.74)
  b.box(c, 0, 2.27, -0.53, 2.05, 0.139, 1.32, 0, 0.031, 0.036)
  b.box(0x5e4a30, 0, 1.09, 1.31, 2.18, 0.18, 2.87)
  b.box(0x605a3b, 0, 1.53, 0.029, 2.13, 0.93, 0.12)
  for (const d of [-1, 1]) {
    for (const z of [-1.7, 1.23, 2.09]) {
      b.cyl(tire, d * 0.927, 0.5, z, 0.47, 0.324, 14, 0, 1.571)
      b.cyl(iron, d * 1.098, 0.5, z, 0.277, 0.105, 11, 0, 1.571)
      b.cyl(rust, d * 1.153, 0.5, z, 0.111, 0.089, 9, 0, 1.571)
    }
    b.box(c, d * 0.97, 1.14, -1.7, 0.48, 0.12, 1.68)
    b.cyl(d < 0 ? 0xd8b980 : iron, d * 0.849, 1.28, -2.44, 0.14, 0.182, 9, 1.571)
    for (const z of [-1.04, 0]) b.box(c, d * 0.916, 1.83, z, 0.072, 0.86, 0.071)
    b.box(c, d * 0.965, 1.22, -0.52, 0.094, 0.55, 1.09)
    for (let i = 0; i < 4; i++)
      b.box(
        tint(oak, 0.58 + i * 0.065),
        d * 1.043,
        1.27 + i * 0.175,
        1.39,
        0.094,
        0.141,
        2.74,
        0,
        0,
        i * 0.027
      )
    for (const z of [0.14, 1.36, 2.63]) b.box(iron, d * 1.116, 1.48, z, 0.073, 0.877, 0.105)
  }
  b.cyl(tire, 0, 1.78, 2.02, 0.472, 0.34, 14, 0.49)
  b.box(0x775534, -0.46, 1.51, 0.84, 0.73, 0.65, 0.87, 0, 0.26)
  b.box(0x39372a, 0.28, 1.23, -0.72, 0.35, 0.184, 1.01)
  b.box(0x87704c, 0.48, 1.64, -1.91, 0.63, 0.064, 1.23, 0.17, 0.05, 0.13)
}

export function timber(b: Batch, standing: boolean) {
  if (standing) {
    b.cyl(bark, 0, 0.28, 0, 0.38, 0.72, 9, 0, 0, 0.83)
    b.cyl(0xbd9664, 0, 0.645, 0, 0.291, 0.027, 9)
    for (let i = 0; i < 7; i++) {
      const a = i * 2.39
      b.beam(bark, [0, 0.37, 0], [Math.sin(a) * 0.76, 0.015, Math.cos(a) * 0.76], 0.18, 0.046)
    }
    b.beam(oak, [0.23, 0.51, 0], [0.22, 0.98, -0.05], 0.093, 0.01)
    return
  }
  b.beam(bark, [0, 0.35, 0], [0, 0.19, -5.69], 0.287, 0.117, 8)
  b.cyl(0xd1a66f, 0, 0.35, 0.011, 0.247, 0.047, 8, 1.54)
  for (let i = 1; i < 9; i++) {
    const x = i % 2 ? -0.87 : 1.03
    b.beam(0x493826, [0, 0.24, -i * 0.59], [x, 0.32 + (i % 3) * 0.19, -i * 0.59 - 0.715], 0.084, 0.024, 5)
    if (i > 4)
      b.rock(
        tint(0x405933, 0.73 + 0.07 * i),
        x * 0.56,
        0.57,
        -i * 0.59 - 0.58,
        0.77,
        0.41,
        0.51,
        0,
        x * 0.48
      )
  }
  for (let i = 1; i < 7; i++)
    b.box(oak, Math.sin(i) * 0.69, 0.145, -i * 0.29, 0.095, 0.091, 0.73, 0.18, i * 0.91)
}
export function crossings(b: Batch) {
  const r = randomizer(61478)
  // Weathered timber bridge with staggered boards, rivets and stout pilings.
  for (let n = 0; n < 26; n++) {
    const z = 15.45 + n * 0.34
    const y = height(1.25, z)
    b.box(
      tint(0x836344, 0.8 + r() * 0.38),
      1.25,
      y - 0.066,
      z,
      7.23 + r() * 0.14,
      0.207,
      0.327,
      0.008,
      0,
      r() * 0.003
    )
    for (const dir of [-1, 1]) {
      if (n % 2 === 0) b.cyl(iron, 1.25 + dir * 2.67, y + 0.047, z, 0.048, 0.027, 6)
      for (let j = 0; j < 2; j++)
        b.box(
          tint(bark, 0.79 + r() * 0.35),
          1.25 + dir * r() * 2.4,
          y + 0.04,
          z + r() * 0.19 - 0.095,
          r() * 1.71,
          0.007,
          0.012
        )
    }
  }
  for (const d of [-1, 1]) {
    const x = 1.25 + d * 3.39
    b.box(0x493623, x, 0.17, 19.71, 0.37, 0.42, 9.23)
    for (let j = 0; j < 5; j++) {
      const z = 15.5 + 2.09 * j
      b.cyl(tint(oak, 0.82 + j * 0.05), x, 0.38, z, 0.181, 2.02, 8)
      b.cyl(iron, x, 1.267, z, 0.186, 0.134, 8)
      b.cyl(0xc6a579, x, 1.398, z, 0.144, 0.019, 8)
      if (j < 4) {
        if (d === 1 && j === 2) b.beam(oak, [x, 1.13, z], [x + 0.21, 0.77, z + 0.85], 0.094)
        else b.box(0x745234, x, 1.15, z + 1.041, 0.165, 0.19, 2.12)
      }
    }
  }
  for (let i = 0; i < 172; i++) {
    const x = r() * 132 - 66,
      z = creek(x) + (i % 2 ? 1 : -1) * (1.44 + r() * 1.24)
    if (Math.abs(x - 1.25) < 4.1) continue
    b.rock(
      tint(0x767266, 0.52 + r() * 0.69),
      x,
      height(x, z) + 0.097,
      z,
      0.15 + r() * 0.61,
      0.14 + r() * 0.36,
      0.23 + r() * 0.42,
      r(),
      r()
    )
  }
  for (const [, x, z] of spawn.filter((u) => u[0] === 'squad')) {
    const y = height(x, z)
    b.box(0x352f22, x, y + 0.024, z, 4.61, 0.056, 1.99)
    for (const ds of [-1, 1]) {
      for (let i = 0; i < 11; i++) {
        const px = x + (0.432 * i - 2.1),
          pz = z + 1.01 * ds
        b.rock(
          tint(0x60503b, 0.69 + r() * 0.41),
          px,
          height(px, pz) + 0.18,
          pz,
          0.53,
          0.33 + r() * 0.187,
          0.44
        )
        if (ds === 1)
          b.box(
            tint(0x82794d, 0.78 + 0.29 * r()),
            px,
            y + 0.51,
            pz,
            0.474,
            0.226,
            0.464,
            0.11,
            0.104 * i,
            0.06
          )
      }
    }
    for (let j = 0; j < 12; j++)
      b.box(tint(bark, 0.67 + r() * 0.47), x - 2 + j * 0.35, y + 0.08, z, 0.32, 0.09, 1.57)
  }
  for (const [z, side] of [
    [41, -1],
    [30, 1],
    [-12, 1],
    [-19, -1],
    [-32, -1],
  ]) {
    const x = mainRoad(z) + side * 5.69
    const stump = new Batch()
    timber(stump, true)
    const g = stump.geo()
    b.add(g, 0xffffff, x, height(x, z), z, 0.89, 0.84, 0.89)
    g.dispose()
  }
}
