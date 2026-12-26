import * as T from 'three'
import { specs, roster, clamp, type Model, type Allied } from './data.ts'
import type { Unit } from './sim.ts'
import { soldierOffset } from './infantry.ts'
import { Batch, paint, tint, type V } from './mesh.ts'
const pi = Math.PI,
  half = pi / 2
const steel = 0x363934,
  rubber = 0x20231f,
  rim = 0x6c6855,
  chalk = 0xebe7cd
function star(b: Batch, x: number, y: number, z: number, r: number, side = 0) {
  const v = (a: number, k: number): V =>
    side
      ? [x, y + Math.cos(a) * k * r, z + Math.sin(a) * k * r]
      : [x + Math.sin(a) * k * r, y, z - Math.cos(a) * k * r]
  for (let i = 0; i < 10; i++)
    b.tri([x, y, z], v((i * pi) / 5, i % 2 ? 0.4 : 1), v(((i + 1) * pi) / 5, i % 2 ? 1 : 0.4), chalk)
  if (side) return
  for (let i = 0; i < 44; i++) {
    const a = (i * pi) / 22,
      c = a + pi / 22
    b.quad(v(a, 1.13), v(a, 1.24), v(c, 1.24), v(c, 1.13), chalk)
  }
}
function suspension(b: Batch, w: number, l: number, n: number, c: number, german: boolean, thrown = 0) {
  const track = w * (german ? 0.205 : 0.176),
    x = (w - track) / 2,
    outer = l * 0.44
  for (const sign of [-1, 1]) {
    const dx = x * sign,
      edge = sign * (w / 2 + 0.01)
    const broken = thrown === sign
    if (!broken) b.box(rubber, dx, 0.585, 0, track * 0.8, 0.8, l * 0.85)
    for (const y of broken ? [0.115] : [0.115, 1.09]) b.box(steel, dx, y, 0, track, 0.15, 2 * outer)
    for (let i = 0; i < n; i++) {
      const z = (i - (n - 1) / 2) * ((l * 0.72) / (n - 1)),
        r = Math.min(0.48, (l * 0.34) / (n - 1))
      if (!german && i % 2 === 0) {
        const mid = z + (l * 0.36) / (n - 1)
        b.box(c, edge, 0.897, mid, 0.1, 0.23, 0.59)
        for (const a of [-1, 1]) b.box(c, edge, r + 0.31, mid + 0.24 * a, 0.09, 0.48, 0.105, 0, 0.72 * a)
      }
    }
    for (const a of [-1, 1]) {
      b.cyl(steel, dx, 0.644, a * outer, 0.446, track, 16, 0, half)
      b.cyl(c, edge, 0.644, a * outer, 0.342, 0.06, 12, 0, half)
      b.cyl(rim, edge + sign * 0.04, 0.644, a * outer, 0.152, 0.1, 10, 0, half)
      if (broken && a < 0) continue
      for (let i = 0; i < 10; i++) {
        const t = 0.314 * (i + 0.5)
        b.box(
          0x4e4b41,
          dx,
          0.61 + Math.cos(t) * 0.5,
          a * (outer + 0.49 * Math.sin(t)),
          track + 0.05,
          0.102,
          0.142,
          a * t
        )
      }
    }
    for (let z = -outer; z < outer; z += 0.208) {
      for (const y of broken ? [0.06] : [1.185, 0.06])
        b.box(0x504d43, dx, y, z, track + 0.042, 0.085, 0.155)
    }
    if (broken) {
      // The upper run has slipped off the idler and lies alongside the hull.
      for (let i = 0; i < 18; i++) {
        const t = i / 17
        const x = dx + sign * (0.22 + 0.82 * Math.sin(2.2 * t))
        const y = 0.108 + 1.015 * Math.max(0, 1 - t * 2.5)
        const z = outer - t * 3.32
        b.box(steel, x, y, z, track, 0.129, 0.224, t < 0.4 ? -0.63 : 0, -0.39 * sign * Math.cos(2.2 * t))
        b.box(0x8b7d66, x, y + 0.073, z, track + 0.04, 0.06, 0.093, t < 0.4 ? -0.63 : 0)
      }
      for (let j = 0; j < 4; j++)
        b.box(
          0x665c4f,
          dx + sign * j * 0.17,
          0.09,
          -outer - 0.18 - j * 0.21,
          track,
          0.13,
          0.155,
          0,
          -sign * 0.5
        )
    }
    b.box(tint(c, 0.83), dx, 1.223, 0, track + 0.095, 0.08, l * 0.993)
    b.box(c, dx, 1.14, -l * 0.505, track + 0.09, 0.1, 0.29, -0.65)
  }
}
function tank(model: Model, h: Batch, t: Batch, barrel: Batch, base: Batch) {
  const s = specs[model],
    w = s.width,
    l = s.length,
    usa = roster.includes(model as Allied)
  const jumbo = model === 'jumbo',
    light = model === 'stuart' || model === 'luchs',
    tiger = model === 'tiger'
  const c = usa
    ? light
      ? 0x7e824a
      : jumbo
        ? 0x687247
        : 0x788049
    : tiger
      ? 0xa99a72
      : model === 'panther'
        ? 0x918960
        : 0x9c9277
  const dark = tint(c, 0.58),
    lit = tint(c, 1.27)
  suspension(base, w, l, light ? (usa ? 4 : 5) : usa ? 6 : 8, 0x565941, !usa)
  h.box(0x454634, 0, 0.83, 0.02, w * 0.67, 0.93, l * 0.96)
  const top = light ? 1.59 : 1.88,
    front = tiger || model === 'panzer' ? 0.15 : usa ? 0.88 : 1.04
  h.loft(c, [
    [0.84, w * 0.672, l * 0.995, 0, 0.09],
    [1.225, w * 0.934, l * 0.986, 0, 0.12],
    [top - 0.065, w * 0.91, l * 0.99 - front - 0.13, front * 0.5 - 0.065, 0.13],
    [top, w * 0.87, l * 0.97 - front - 0.13, front * 0.5 - 0.065, 0.15],
  ])
  const tw = w * (jumbo ? 0.819 : usa ? 0.752 : 0.717),
    th = light ? 0.7 : 0.826
  const pivot = -l * 0.068
  for (const a of [-1, 1]) {
    const edge = a * w * 0.454
    h.box(dark, edge, 1.34, 0.06, 0.069, 0.14, l * 0.69)
    if (jumbo) {
      h.box(c, edge, 1.57, 0.11, 0.115, 0.578, 4.49)
      for (let i = 0; i < 6; i++) h.box(dark, edge, 1.206, i * 0.669 - 1.643, 0.24, 0.06, 0.078)
      h.box(lit, a * 1.15, top + 0.062, 1.35, 0.109, 0.122, 1.349)
    }
    if (usa) {
      star(h, edge + a * (jumbo ? 0.062 : 0.028), 1.594, 0.28, 0.237, a)
      h.box(dark, edge, 1.51, 1.73, 0.19, 0.476, 0.685)
      h.box(0x90905d, edge, 1.76, 1.73, 0.218, 0.07, 0.724)
      for (const j of [-1, 1]) h.box(0x464934, edge + a * 0.1, 1.51, 1.73 + 0.2 * j, 0.028, 0.51, 0.046)
    } else {
      h.box(chalk, edge + a * 0.04, 1.581, 0.05, 0.03, 0.46, 0.164)
      h.box(chalk, edge + a * 0.04, 1.581, 0.05, 0.03, 0.164, 0.46)
      h.box(steel, edge + a * 0.065, 1.581, 0.05, 0.02, 0.46, 0.092)
      h.box(steel, edge + a * 0.065, 1.581, 0.05, 0.02, 0.092, 0.46)
    }
    for (let i = 0; i < 8; i++)
      h.cyl(lit, edge + a * 0.064, 1.78, -1.26 + i * 0.401, 0.028, 0.022, 6, 0, half)
    const head = a * w * 0.357
    h.cyl(steel, head, top - 0.23, -l * 0.469 + front * 0.5, 0.135, 0.14, 10, half)
    h.cyl(0xeed494, head, top - 0.23, -l * 0.469 + front * 0.5 - 0.081, 0.1, 0.02, 10, half)
    h.cyl(dark, a * w * 0.179, top + 0.012, -l * 0.285, 0.27, 0.064)
    h.box(steel, a * w * 0.179, top + 0.074, -l * 0.302, 0.261, 0.092, 0.102)
    h.box(tint(c, 0.67), a * w * 0.217, top + 0.008, l * 0.329, w * 0.303, 0.04, l * 0.269)
    for (let i = 0; i < 10; i++)
      h.box(
        i % 2 ? dark : steel,
        a * w * 0.217,
        top + 0.04,
        l * (0.225 + i * 0.023),
        w * 0.273,
        0.059,
        0.069
      )
    h.box(steel, a * w * 0.292, 1.352, l * 0.493, 0.25, 0.36, 0.15)
    h.cyl(0x292921, a * w * 0.292, 1.45, l * 0.513, 0.111, 0.122, 10, half)
    h.box(0xa4381e, a * w * 0.397, 1.39, l * 0.49, 0.1, 0.115, 0.06)
  }
  // Canvas roll, straps, pioneer tools and spare track links.
  const z = l * 0.423
  h.cyl(0x9c895d, -w * 0.063, top + 0.17, z, 0.19, w * 0.54, 10, 0, half)
  for (const a of [-1, 1])
    h.cyl(0x504637, -w * 0.063 + a * w * 0.18, top + 0.17, z, 0.201, 0.069, 10, 0, half)
  h.box(0x8c693f, w * 0.39, top + 0.049, l * 0.284, 0.061, 0.063, 1.28)
  h.box(steel, w * 0.39, top + 0.069, l * 0.38, 0.201, 0.037, 0.297)
  if (usa)
    for (let i = 0; i < 5; i++)
      h.box(steel, (i - 2) * 0.21, top - 0.29, -l * 0.49 + front * 0.55, 0.18, 0.086, 0.421, -0.63)
  t.cyl(steel, 0, 0.034, 0, tw * 0.47, 0.151, 20)
  if (tiger || model === 'sherman' || jumbo) {
    t.cyl(dark, 0, 0.122, 0.051, tw * 0.499, 0.162, 22)
    t.cyl(c, 0, th * 0.49 + 0.05, 0.035, tw * 0.515, th * 0.75, 22, 0, 0, 0.955)
    t.cyl(lit, 0, th * 0.877 + 0.04, 0.035, tw * 0.493, th * 0.105, 22, 0, 0, 0.92)
    t.cyl(c, 0, th * 0.96 + 0.04, 0.035, tw * 0.457, th * 0.076, 22, 0, 0, 0.922)
    t.loft(c, [
      [0.18, tw * 0.75, tw * 0.63, tw * 0.27, 0.196],
      [th * 0.84, tw * 0.717, tw * 0.56, tw * 0.27, 0.171],
    ])
  } else {
    t.loft(c, [
      [0.09, tw, tw * 1.18, 0, 0.35],
      [th * 0.92, tw * 0.83, tw * 1.04, 0.074, 0.27],
      [th, tw * 0.785, tw * 0.975, 0.084, 0.23],
    ])
  }
  const roof = th + (usa && !light ? 0.048 : tiger ? 0.05 : 0)
  const back = tw * 0.578
  t.box(dark, 0, th * 0.54, back, tw * 0.65, 0.48, 0.311)
  t.box(c, 0, th * 0.81, back, tw * 0.678, 0.052, 0.33)
  for (const a of [-1, 1]) {
    t.box(steel, a * tw * 0.227, th * 0.526, back + 0.16, 0.058, 0.45, 0.038)
    if (usa && !light) star(t, a * (tw * 0.51), 0.478, 0.033, 0.281, a)
    t.cyl(dark, a * tw * 0.217, roof + 0.038, 0.23, 0.233, 0.098, 14)
    t.cyl(lit, a * tw * 0.217, roof + 0.107, 0.23, 0.209, 0.043, 14)
    t.box(steel, a * tw * 0.217, roof + 0.151, 0.216, 0.203, 0.059, 0.061)
  }
  if (jumbo) {
    t.cyl(dark, -0.43, roof + 0.178, 0.26, 0.298, 0.19, 14)
    t.cyl(c, -0.43, roof + 0.287, 0.26, 0.28, 0.067, 14)
    for (let i = 0; i < 6; i++)
      t.box(
        steel,
        -0.43 + Math.sin((i * Math.PI) / 3) * 0.296,
        roof + 0.218,
        0.26 + Math.cos((i * Math.PI) / 3) * 0.296,
        0.082,
        0.048,
        0.049,
        0,
        (i * Math.PI) / 3
      )
    for (const a of [-1, 1]) h.box(c, a * 0.984, 1.428, 1.163, 0.316, 0.176, 0.62)
  }
  if (usa) star(t, 0, roof + 0.011, -tw * 0.13, tw * 0.178)
  else {
    t.cyl(dark, 0.329, roof + 0.115, 0.234, 0.327, 0.241)
    t.cyl(c, 0.329, roof + 0.264, 0.234, 0.31, 0.068)
  }
  const ax = -tw * 0.32
  t.cyl(steel, ax, roof + 0.091, 0.56, 0.063, 0.238, 8)
  t.beam(0x2a2a23, [ax, roof + 0.18, 0.56], [ax - 0.075, roof + 1.64, 0.792], 0.018, 0.008)
  if (usa) {
    t.cyl(steel, 0.46, roof + 0.243, 0.46, 0.057, 0.406, 8)
    t.box(steel, 0.46, roof + 0.449, 0.341, 0.153, 0.171, 0.532)
    t.box(0x52593a, 0.321, roof + 0.4, 0.341, 0.174, 0.179, 0.292)
    t.cyl(rubber, 0.46, roof + 0.456, -0.289, 0.039, 0.855, 8, half)
  }
  const r = light ? 0.079 : jumbo ? 0.139 : 0.119,
    gunY = th * 0.515
  t.cyl(dark, 0, gunY, -tw * 0.409, 0.352, tw * 0.562, 12, 0, half)
  t.box(c, 0, gunY, -tw * 0.481, tw * (jumbo ? 0.648 : 0.516), jumbo ? 0.71 : 0.519, 0.298)
  const reach = light ? 2.08 : usa ? 3.23 : tiger ? 4.66 : 4.62,
    len = reach - tw * 0.49
  barrel.cyl(c, 0, gunY, -reach + len * 0.5, r, len, 12, half, 0, 1.26)
  barrel.cyl(dark, 0, gunY, -tw * 0.539 - 0.2, r * 1.55, 0.482, 12, half)
  barrel.cyl(steel, 0, gunY, -reach, r * 1.13, 0.15, 12, half)
  barrel.cyl(0x11130e, 0, gunY, -reach - 0.081, r * 0.8, 0.021, 12, half)
  if (!usa && !light) {
    barrel.cyl(c, 0, gunY, -reach + 0.128, 0.187, 0.407, 10, half)
    for (const i of [0, 1]) barrel.box(rubber, 0, gunY, -reach + 0.026 + i * 0.159, 0.39, 0.144, 0.083)
  }
  return { top, pivot }
}
function uniform(b: Batch, x: number, z: number) {
  const c = 0x686d52
  for (const a of [-1, 1]) {
    b.box(c, x + 0.27 * a, 1.18, z - 0.24, 0.19, 0.184, 0.58, -0.18)
    b.rock(0xc1976e, x + 0.27 * a, 1.234, z - 0.55, 0.095, 0.098, 0.119)
  }
  b.box(c, x, 0.98, z, 0.484, 0.713, 0.33)
  b.box(0x493c2f, x, 0.814, z, 0.529, 0.09, 0.366)
  b.box(0x565039, x, 1.104, z + 0.23, 0.393, 0.43, 0.217)
  b.cyl(0xc79a72, x, 1.472, z, 0.153, 0.312, 8)
  b.cyl(0x434b3b, x, 1.642, z, 0.241, 0.182, 9, 0, 0, 0.68)
  b.cyl(0x393e33, x, 1.56, z, 0.254, 0.068, 10)
}
function kit(b: Batch, x: number, z: number, launcher: boolean) {
  if (launcher) {
    b.cyl(0x50553f, x + 0.257, 1.391, z - 0.217, 0.105, 1.82, 10, half)
    b.box(0x686a51, x + 0.32, 1.415, z - 0.657, 0.483, 0.429, 0.04)
    b.cyl(0x23261c, x + 0.257, 1.391, z - 1.13, 0.087, 0.027, 10, half)
  } else b.box(steel, x + 0.13, 1.268, z - 0.556, 0.076, 0.113, 1.073)
}
export function soldier(b: Batch, x: number, z: number, launcher: boolean) {
  uniform(b, x, z)
  kit(b, x, z, launcher)
  for (const a of [-1, 1]) {
    b.box(0x302e25, x + a * 0.18, 0.158, z - 0.009, 0.19, 0.257, 0.36)
    b.box(0x686d52, x + 0.176 * a, 0.456, z, 0.224, 0.633, 0.24, 0, 0, 0.07 * a)
  }
}
// The feet share the same offsets as AP collision. Bend the hips and knees
// separately so a team can run, crouch behind cover and stand to aim.
function rocketTeam(parent: T.Object3D) {
  const parts: T.BufferGeometry[] = []
  const create = (build: (b: Batch) => void) => {
    const batch = new Batch()
    build(batch)
    const mesh = batch.mesh()
    parts.push(mesh.geometry)
    return mesh
  }
  const launcher = create((b) => kit(b, 0, 0, true))
  launcher.geometry.translate(0, -0.82, 0)
  const people = [0, 1].map((index) => {
    const hip = new T.Group()
    parent.add(hip)
    const torso = create((b) => uniform(b, 0, 0))
    torso.geometry.translate(0, -0.82, 0)
    const rifle = create((b) => kit(b, 0, 0, false))
    rifle.geometry.translate(0, -0.82, 0)
    torso.add(rifle)
    hip.add(torso)
    const legs = [-1, 1].map((side) => {
      const thigh = create((b) => b.box(0x686d52, 0, -0.16, 0, 0.218, 0.38, 0.244))
      const shin = create((b) => {
        b.box(0x555c46, 0, -0.155, 0, 0.195, 0.38, 0.204)
        b.box(0x302e25, 0, -0.306, 0, 0.208, 0.219, 0.31)
        b.box(0x292920, 0, -0.403, -0.076, 0.216, 0.128, 0.395)
      })
      thigh.position.x = side * 0.15
      shin.position.y = -0.35
      thigh.add(shin)
      hip.add(thigh)
      return { thigh, shin, side }
    })
    return (u: Unit) => {
      const s = u.squad!
      hip.visible = !!(s.members & (1 << index))
      if (!hip.visible) return
      const gunner = index === 0 || !(s.members & 1)
      if (gunner && launcher.parent !== torso) torso.add(launcher)
      rifle.visible = !gunner
      const position = soldierOffset(s, index)
      const stride = u.traveled * 3.9 + index * 1.83
      const run = clamp(Math.abs(u.speed) / 2.3)
      const duck = s.crouch
      hip.position.set(
        position.x,
        0.82 - duck * 0.4 - 0.073 * run * Math.abs(Math.sin(stride)),
        position.z + duck * 0.16
      )
      torso.rotation.x = -0.19 * run - 0.45 * duck
      torso.rotation.z = 0.062 * Math.cos(stride) * run
      for (const { thigh, shin, side } of legs) {
        const phase = Math.sin(stride) * side
        thigh.rotation.x = duck * 1.1 + run * (0.18 + phase * 0.74)
        shin.rotation.x = -duck * 2.18 - run * (0.37 + 0.72 * Math.max(0, -Math.cos(stride) * side))
      }
    }
  })
  return {
    update: (u: Unit) => {
      for (const update of people) update(u)
    },
    dispose: () => parts.forEach((g) => g.dispose()),
  }
}
function support(m: Model, h: Batch, t: Batch) {
  if (m !== 'squad') {
    const c = 0x898460
    for (const a of [-1, 1]) {
      h.cyl(rubber, 1.193 * a, 0.582, 0, 0.56, 0.332, 16, 0, half)
      h.cyl(c, 1.38 * a, 0.582, 0, 0.418, 0.058, 14, 0, half)
      h.beam(c, [a * 0.536, 0.638, 0], [a * 1.353, 0.143, 3.017], 0.19, 0.105)
      t.box(c, a * 0.798, 1.473, -0.54, 1.263, 1.37, 0.13, -0.19, -0.184 * a)
    }
    h.box(c, 0, 0.64, 0, 2.39, 0.32, 0.61)
    t.box(steel, 0, 1.223, 0, 0.612, 0.937, 1.24)
    t.cyl(c, 0, 1.468, -2.562, 0.134, 5.44, 12, half)
    t.cyl(darkGun, 0, 1.468, -1.36, 0.213, 2.52, 12, half)
    t.cyl(steel, 0, 1.468, -5.193, 0.201, 0.436, 12, half)
    // Scrim net and branches break up the gun shield silhouette.
    for (const d of [-1, 1]) {
      for (let i = 0; i < 8; i++) {
        const x = d * (0.28 + i * 0.19)
        const h = 2.151 - Math.sin(i * 0.52) * 0.22
        t.beam(0x454a2b, [x, h, -0.76], [x + 0.13 * d, 0.94, 1.06], 0.022)
        for (let j = 0; j < 5; j++) {
          const z = -0.78 + j * 0.39,
            y = h - j * 0.244
          t.beam(0x505039, [x, y, z], [x + 0.25 * d, y - 0.11, z], 0.017)
          if ((j + i) % 3)
            t.rock(
              [0x46532b, 0x7d7b46, 0x696535, 0x524f2c][(j + 2 * i) % 4],
              x,
              y,
              z,
              0.22,
              0.146,
              0.335,
              i * 0.25,
              j * 1.56
            )
        }
      }
      for (let i = 0; i < 5; i++)
        h.rock(0x4e5c2d, d * 1.52, 0.48 + i * 0.16, -0.41 + i * 0.23, 0.41, 0.37, 0.45, 1.23 * i)
    }
    soldier(t, -0.873, 1.429, false)
  }
  return { top: 0, pivot: 0 }
}
const darkGun = 0x5e5d43
function roadWheels(model: Model) {
  const spec = specs[model],
    usa = roster.includes(model as Allied)
  const n = model === 'stuart' ? 4 : model === 'luchs' ? 5 : usa ? 6 : 8
  const width = spec.width * (usa ? 0.176 : 0.205)
  const radius = Math.min(0.48, (spec.length * 0.34) / (n - 1))
  const b = new Batch()
  b.cyl(rubber, 0, 0, 0, radius, width, 16, 0, half)
  for (const sign of [-1, 1]) {
    const edge = sign * (width * 0.5 + 0.01)
    b.cyl(0x565941, edge, 0, 0, radius * 0.81, 0.046, 14, 0, half)
    b.cyl(steel, edge + sign * 0.025, 0, 0, radius * 0.59, 0.05, 12, 0, half)
    b.cyl(0x666a50, edge + sign * 0.055, 0, 0, radius * 0.34, 0.07, 10, 0, half)
    for (let j = 0; j < 6; j++)
      b.cyl(
        0x868064,
        edge + sign * 0.057,
        Math.sin((j * pi) / 3) * radius * 0.48,
        Math.cos((j * pi) / 3) * radius * 0.48,
        0.031,
        0.031,
        5,
        0,
        half
      )
  }
  const mesh = new T.InstancedMesh(b.geo(), paint, 2 * n)
  mesh.castShadow = mesh.receiveShadow = true
  mesh.frustumCulled = false
  const points: { x: number; y: number; z: number }[] = []
  const transform = new T.Matrix4()
  for (const a of [-1, 1])
    for (let i = 0; i < n; i++) {
      const x = a * (spec.width - width) * 0.5,
        y = radius + 0.143,
        z = (i / (n - 1) - 0.5) * spec.length * 0.72
      mesh.setMatrixAt(points.length, transform.makeTranslation(x, y, z))
      points.push({ x, y, z })
    }
  return { mesh, points, radius }
}
function grime() {
  const mat = paint.clone(),
    mud = { value: 0 }
  mat.onBeforeCompile = (s, renderer) => {
    paint.onBeforeCompile(s, renderer)
    s.uniforms.mud = mud
    s.vertexShader =
      'varying vec3 bodyPos;\n' +
      s.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\nbodyPos=position;')
    s.fragmentShader =
      'uniform float mud;varying vec3 bodyPos;\n' +
      s.fragmentShader.replace(
        '#include <map_fragment>',
        `
      #include <map_fragment>
      float fleck=fract(sin(dot(floor((bodyPos.xz+bodyPos.y*vec2(0.47,1.32))*27.),vec2(13.1,57.3)))*5321.);
      float dirt=(1.-smoothstep(.24,1.7,bodyPos.y+.46*fleck))*(.16+mud);
      diffuseColor.rgb=mix(diffuseColor.rgb, vec3(.145,.078,.036)*(.55+fleck*.8),clamp(dirt,0.,.91));
    `
      )
  }
  mat.customProgramCacheKey = () => 'hull-mud'
  return { mat, mud }
}
export function vehicle(model: Model) {
  const h = new Batch(),
    t = new Batch(),
    b = new Batch(),
    base = new Batch()
  const supportUnit = model === 'squad' || model === 'pak'
  const { top, pivot } = supportUnit ? support(model, h, t) : tank(model, h, t, b, base)
  const body = grime()
  const root = new T.Group(),
    hull = h.mesh(body.mat),
    turret = t.mesh(),
    gun = b.mesh(),
    tracks = base.mesh(body.mat),
    wheels = supportUnit ? undefined : roadWheels(model)
  if (wheels) root.add(wheels.mesh, tracks)
  root.add(hull)
  hull.add(turret)
  turret.add(gun)
  turret.position.set(0, top, pivot)
  const crew = model === 'squad' ? rocketTeam(turret) : undefined
  const intact = tracks.geometry
  let side = 0
  function setTrack(damaged: number) {
    if (!wheels || side === damaged) return
    if (side) tracks.geometry.dispose()
    side = damaged
    if (!side) {
      tracks.geometry = intact
      return
    }
    const s = specs[model],
      batch = new Batch()
    suspension(
      batch,
      s.width,
      s.length,
      wheels.points.length / 2,
      0x565941,
      !roster.includes(model as Allied),
      side
    )
    tracks.geometry = batch.geo()
  }
  function dispose() {
    crew?.dispose()
    if (side) intact.dispose()
    for (const x of [hull, turret, gun, tracks]) x.geometry.dispose()
    if (wheels) {
      wheels.mesh.dispose()
      wheels.mesh.geometry.dispose()
    }
    body.mat.dispose()
  }
  return { root, hull, turret, gun, tracks, wheels, mud: body.mud, crew, setTrack, dispose }
}
