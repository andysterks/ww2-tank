import * as T from 'three'
import { clamp, dist, height, offset, specs, wetness, type Point } from './data.ts'
import type { Battle, Effect, Unit } from './sim.ts'
import { Motion } from './motion.ts'
export function radial(shadow = false) {
  const c = document.createElement('canvas')
  c.width = c.height = 96
  const ctx = c.getContext('2d')!,
    g = ctx.createRadialGradient(48, 48, 0, 48, 48, 48)
  g.addColorStop(0, '#fff')
  g.addColorStop(0.39, shadow ? '#ffffffc9' : '#ffffffad')
  g.addColorStop(0.72, '#ffffff48')
  g.addColorStop(1, '#ffffff00')
  ctx.fillStyle = g
  ctx.fillRect(0, 0, 96, 96)
  return new T.CanvasTexture(c)
}
export const softSpot = radial(true)
export function shadow(size: number, opacity: number, aspect = 1) {
  const m = new T.Mesh(
    new T.PlaneGeometry(size, size * aspect),
    new T.MeshBasicMaterial({
      map: softSpot,
      color: 0x130e08,
      depthWrite: false,
      transparent: true,
      opacity,
    })
  )
  m.rotation.x = -Math.PI / 2
  return m
}

const random = Math.random,
  color = new T.Color(),
  dummy = new T.Object3D()
interface Particle {
  pos: T.Vector3
  age: number
  life: number
  vel: T.Vector3
  size: number
  end: number
  alpha: number
  gravity: number
  glow: boolean
  color: number
}
interface Chip {
  pos: T.Vector3
  vel: T.Vector3
  size: T.Vector3
  spin: number
  life: number
  color: number
  spark: boolean
}
// Emit hundreds of soft particles using two draw calls, including on mobile.
class Mist {
  material: T.ShaderMaterial
  mesh: T.InstancedMesh
  rgba = new T.InstancedBufferAttribute(new Float32Array(4 * 768), 4)
  constructor(glow: boolean) {
    this.material = new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      blending: glow ? T.AdditiveBlending : T.NormalBlending,
      vertexShader: `attribute vec4 shade;
        varying vec4 pigment; varying vec2 coord;
        void main(){
          coord=uv*2.-1.;pigment=shade;
          vec4 v=modelViewMatrix*instanceMatrix[3];
          v.xy+=position.xy*instanceMatrix[0].x;
          gl_Position=projectionMatrix*v;
        }`,
      fragmentShader: `varying vec4 pigment; varying vec2 coord;
        void main(){
          float r=dot(coord,coord);
          float alpha=pow(max(0.,1.-r),2.5);
          gl_FragColor=vec4(pigment.rgb,pigment.a*alpha);
          #include <colorspace_fragment>
        }`,
    })
    const g = new T.PlaneGeometry()
    g.setAttribute('shade', this.rgba)
    this.mesh = new T.InstancedMesh(g, this.material, 768)
    this.mesh.count = 0
    this.mesh.frustumCulled = false
    this.mesh.renderOrder = glow ? 4 : 3
    this.mesh.instanceMatrix.setUsage(T.DynamicDrawUsage)
    this.rgba.setUsage(T.DynamicDrawUsage)
  }
  push(q: Particle, f: number) {
    if (this.mesh.count >= 768) return
    const i = this.mesh.count++
    const size = q.size * (1 - f) + q.end * f
    const mat = dummy.matrix.makeScale(size, size, size).setPosition(q.pos)
    this.mesh.setMatrixAt(i, mat)
    color.set(q.color)
    this.rgba.setXYZW(i, color.r, color.g, color.b, q.alpha * (1 - f))
  }
  finish() {
    if (!this.mesh.count) return
    this.mesh.instanceMatrix.needsUpdate = this.rgba.needsUpdate = true
  }
}
export class Effects {
  group = new T.Group()
  private particles: Particle[] = []
  private chips: Chip[] = []
  private sparks = new T.InstancedMesh(new T.BoxGeometry(), new T.MeshBasicMaterial(), 384)
  private debris = new T.InstancedMesh(
    new T.DodecahedronGeometry(0.65),
    new T.MeshLambertMaterial({ flatShading: true }),
    384
  )
  private haze = new Mist(false)
  private hot = new Mist(true)
  private motion = new Motion()
  private flash = new T.PointLight(0xffaa4c, 0, 13)
  private firelight = new T.PointLight(0xff630b, 0, 8)
  private dust = 0
  private timer = 0
  private time = 0
  private marks: T.Mesh[] = []
  shake = 0
  constructor() {
    this.sparks.count = this.debris.count = 0
    this.sparks.frustumCulled = this.debris.frustumCulled = false
    this.group.add(
      this.motion.group,
      this.flash,
      this.firelight,
      this.debris,
      this.sparks,
      this.haze.mesh,
      this.hot.mesh
    )
  }
  private puff(
    p: Point,
    y: number,
    color: number,
    size: number,
    end: number,
    alpha: number,
    life: number,
    vx: number,
    vy: number,
    vz: number,
    glow = false,
    gravity = 0
  ) {
    this.particles.push({
      pos: new T.Vector3(p.x, y, p.z),
      age: 0,
      life,
      vel: new T.Vector3(vx, vy, vz),
      size,
      end,
      alpha,
      gravity,
      glow,
      color,
    })
  }
  private scar(p: Point, size: number) {
    const m = shadow(size, 0.91)
    m.position.set(p.x, height(p.x, p.z) + 0.069, p.z)
    this.group.add(m)
    this.marks.push(m)
    if (this.marks.length > 64) {
      const old = this.marks.shift()!
      old.removeFromParent()
      old.geometry.dispose()
      ;(old.material as T.Material).dispose()
    }
  }
  private fragments(e: Effect, y: number, count: number, scale: number, spark = false) {
    const r = random
    const metal = e.type === 'armor' || e.type === 'ricochet'
    const masonry = e.type === 'collapse',
      wood = e.type === 'fall' || e.type === 'crush'
    for (let i = 0; i < count; i++) {
      const a = metal ? (e.yaw ?? 0) + (r() - 0.5) * 2.47 : r() * 6.28
      const size = scale * (0.06 + r() * 0.145)
      const v = (spark ? 7 : 3) * scale * (0.4 + r())
      const c = spark
        ? i % 2
          ? 0xffbf4a
          : 0xffe3a1
        : wood
          ? i % 2
            ? 0x533916
            : 0x888131
          : masonry
            ? [0x8c563e, 0x786c5d, 0x372e28][i % 3]
            : i % 2
              ? 0x654329
              : 0x322619
      this.chips.push({
        pos: new T.Vector3(e.x, y, e.z),
        vel: new T.Vector3(Math.sin(a) * v, (1.12 + r() * 5.66) * scale, -Math.cos(a) * v),
        size: spark
          ? new T.Vector3(0.04, 0.043, 0.18 + r() * 0.34)
          : new T.Vector3(size, size * 0.8, wood ? size * 2.32 : size * 1.3),
        life: spark ? 0.24 + r() * 0.38 : 1.1 + r() * 1.33,
        spin: r() * 7,
        color: c,
        spark,
      })
    }
  }
  event(e: Effect) {
    this.motion.event(e)
    const fire = e.type === 'fire',
      blast = e.type === 'kill' || e.type === 'blast' || e.type === 'secondary'
    const wood = e.type === 'fall' || e.type === 'crush',
      collapse = e.type === 'collapse'
    const metal = e.type === 'armor' || e.type === 'ricochet'
    const ground = height(e.x, e.z)
    const y = e.y ?? ground + (fire ? 2.16 : metal ? 1.58 : wood ? 0.42 : collapse ? 2.25 : 0.91)
    const r = random
    if (e.type === 'splash') {
      for (const side of [-1, 1]) {
        const q = offset(e, (e.yaw ?? 0) + side * 1.57, 1.08)
        this.puff(q, ground + 0.24, 0x947858, 0.44, 0.89, 0.73, 0.49, side * 1.5, 1.48, 0.65, false, 5.26)
      }
      return
    }
    if (metal) {
      this.fragments(e, y, 19, 1, true)
      if (e.type === 'ricochet') {
        const a = e.yaw ?? 0
        this.chips.push({
          pos: new T.Vector3(e.x, y, e.z),
          vel: new T.Vector3(Math.sin(a) * 33, 10, -Math.cos(a) * 33),
          size: new T.Vector3(0.066, 0.06, 1.69),
          life: 0.53,
          spin: 0,
          spark: true,
          color: 0xffefba,
        })
      }
      return
    }
    if (!fire && !blast && !wood && !collapse && e.type !== 'impact') return
    const k = (blast ? 1.52 : fire ? 0.91 : collapse ? 1.59 : 1) * (e.size ?? 1)
    if (!fire && !wood) this.scar(e, blast ? 4.6 : 2.27)
    if (!wood && !collapse) {
      this.shake = Math.max(this.shake, fire && (e.enemy || e.remote) ? 0.045 : 0.154 * k)
      this.flash.position.set(e.x, y + 0.6, e.z)
      this.flash.intensity = 108 * k
      this.puff(e, y, 0xff9126, 1.81 * k, 5.84 * k, 1, 0.33, 0, 0.69, 0, true)
      this.puff(e, y, 0xfff1cb, 1.2 * k, 3.29 * k, 1, 0.18, 0, 0.52, 0, true)
      if (fire) {
        for (let i = 1; i <= 4; i++) {
          const q = offset(e, e.yaw ?? 0, i * 0.53)
          this.puff(q, y, 0xffb347, 2.35 - i * 0.33, 1.56, 0.96, 0.134, 0, 0, 0, true)
        }
      }
      this.fragments(e, y, blast ? 29 : 6, k * 0.83, true)
    }
    if (!fire) this.fragments(e, y, collapse ? 51 : blast ? 31 : 13, k)
    for (let i = 0; i < 12 * k; i++) {
      const a = r() * 6.28,
        dx = Math.cos(a),
        dz = Math.sin(a),
        v = r() * 3 * k
      this.puff(
        e,
        y,
        wood ? 0x7a753c : fire ? 0xb5afa0 : collapse ? 0x8e7e66 : i % 2 ? 0x5d4c3a : 0x3b322d,
        0.54,
        (1.5 + r() * 2.28) * k,
        0.72,
        0.68 + r() * (blast ? 1.78 : 1.06),
        dx * v,
        1 + r() * 2,
        dz * v
      )
      if (blast && i % 2 === 0)
        this.puff(
          e,
          y,
          0xff6413,
          0.66 * k,
          3 * k,
          0.92,
          0.26 + r() * 0.43,
          dx * v,
          1 + r() * 2.31,
          dz * v,
          true
        )
    }
  }

  private plume(u: Unit) {
    const q = u.hp ? offset(u, u.yaw, -specs[u.model].length * 0.39) : u
    const y = height(q.x, q.z) + (u.model === 'pak' ? 1.16 : 1.89)
    const age = u.hp ? 0 : u.wreck
    const power = clamp((16 - age) * 0.21)
    const r = random
    if (u.hp) {
      // A small localized engine fire stays on the rear deck. Keep the
      // crew's sightline clear until the much larger wreck fire takes over.
      this.puff(q, y, 0x1c1a17, 0.84, 2.37, 0.87, 2.15, 0.37, 1.69, 0.19)
      for (const side of [-1, 1]) {
        const p = offset(q, u.yaw + Math.PI / 2, side * 0.46)
        this.puff(p, y + 0.04, 0xff520a, 0.96, 0.32, 0.97, 0.56, r() * 0.32, 1.68, r() * 0.32, true)
        this.puff(p, y, 0xffbc42, 0.61, 0.14, 1, 0.42, 0, 1.2, 0, true)
      }
      return q
    }
    const rise = 1.72 + r() * 0.53
    this.puff(q, y, 0x242421, 1.93, 4.75, 0.86 * power, 3.84, 0.49 + r() * 0.3, rise, r() * 0.54)
    this.puff(q, y + 0.29, 0x454137, 2.18, 3.21, 0.78 * power, 2.81, r() * 0.84, rise, r() - 0.49)
    for (const dir of [-1, 1]) {
      const p = offset(q, u.yaw + 1.57, dir * (0.24 + r() * 0.56))
      this.puff(
        p,
        y,
        0xff570b,
        1.76,
        1.22,
        power,
        0.54 + r() * 0.47,
        r() - 0.34,
        1.73 + r() * 0.57,
        r() - 0.46,
        true
      )
      this.puff(p, y, 0xffae19, 1.28, 0.43, 0.97 * power, 0.399, r() - 0.5, 1.5 + r(), r() - 0.5, true)
    }
    if (r() < 0.49)
      this.puff(q, y, 0xffb453, 0.11, 0.07, 0.95, 2, 0.23 + r(), 1.27 + r() * 2.58, r() - 0.53, true)
    return q
  }
  private exhaust(u: Unit) {
    const q = offset(u, u.yaw, -specs[u.model].length * 0.5)
    const smoke = u.faults.engine !== 0
    const moving = Math.abs(u.speed) > 0.5
    for (const side of [-1, 1]) {
      const src = offset(q, u.yaw + 1.57, side * 0.78)
      this.puff(
        src,
        height(src.x, src.z) + 1.431,
        smoke ? 0x141414 : 0x606660,
        0.34,
        smoke ? 2.33 : 1.45,
        smoke ? 0.91 : moving ? 0.37 : 0.21,
        smoke ? 2.18 : 0.83,
        -0.56 * Math.sin(u.yaw) + 0.35,
        smoke ? 1.15 : 0.6,
        Math.cos(u.yaw) * 0.58
      )
    }
  }
  update(dt: number, game: Battle) {
    const p = game.player
    this.time += dt
    this.shake *= Math.exp(-dt * 11)
    this.flash.intensity *= Math.exp(-dt * 15)
    this.motion.update(dt)
    this.timer += dt
    this.dust += dt
    if (this.dust > 0.051 && Math.abs(p.speed) > 0.71 && p.hp) {
      this.dust = 0
      const wet = wetness(p.x, p.z)
      for (const dir of [-1, 1]) {
        const q = offset(offset(p, p.yaw, p.speed > 0 ? -2 : 2), p.yaw + 1.57, 1.09 * dir)
        this.puff(
          q,
          height(q.x, q.z) + 0.26,
          game.winter ? 0xd4dfeb : wet > 0.47 ? 0x896a46 : 0xcab08b,
          0.59,
          1.84,
          Math.min(0.56, Math.abs(p.speed) * 0.056),
          0.82,
          0.25,
          0.45,
          0
        )
      }
    }
    if (this.timer > 0.113) {
      this.timer = 0
      let closest = 31
      for (const u of [...game.players, ...game.enemies]) {
        if (u.model === 'squad' || u.abandoned || u.departed) continue
        if ((u === p || u.spotted) && u.hp && u.model !== 'pak') this.exhaust(u)
        if ((u.hp && (!u.faults.fire || !(u.spotted || u === p))) || u.wreck >= 16) continue
        const d = dist(u, p)
        if (d > 48) continue
        const q = this.plume(u)
        if (d < closest) {
          closest = d
          this.firelight.position.set(q.x, height(q.x, q.z) + 2.38, q.z)
        }
      }
      this.firelight.intensity = closest === 31 ? 0 : 33 + random() * 28
    }
    this.haze.mesh.count = this.hot.mesh.count = 0
    this.particles = this.particles.filter((a) => {
      a.age += dt
      if (a.age >= a.life) return false
      a.pos.addScaledVector(a.vel, dt)
      a.vel.y -= a.gravity * dt
      const batch = a.glow ? this.hot : this.haze
      batch.push(a, a.age / a.life)
      return true
    })
    this.haze.finish()
    this.hot.finish()
    this.debris.count = this.sparks.count = 0
    this.chips = this.chips.filter((c) => {
      c.life -= dt
      if (c.life <= 0) return false
      c.pos.addScaledVector(c.vel, dt)
      c.vel.y -= dt * 14
      const y = height(c.pos.x, c.pos.z) + c.size.y * 0.44
      if (c.pos.y < y) {
        if (c.spark) return false
        c.pos.y = y
        c.vel.y *= -0.26
        c.vel.x *= 0.58
        c.vel.z *= 0.58
        c.spin *= 0.46
      }
      const mesh = c.spark ? this.sparks : this.debris
      if (mesh.count >= 384) return false
      dummy.position.copy(c.pos)
      dummy.scale.copy(c.size).multiplyScalar(clamp(c.life * 5))
      if (c.spark)
        dummy.rotation.set(
          -Math.atan2(c.vel.y, Math.hypot(c.vel.x, c.vel.z)),
          Math.atan2(c.vel.x, c.vel.z),
          0,
          'YXZ'
        )
      else dummy.rotation.set(c.spin * this.time, c.spin, c.spin * 1.2 * this.time)
      dummy.updateMatrix()
      mesh.setColorAt(mesh.count, color.set(c.color))
      mesh.setMatrixAt(mesh.count++, dummy.matrix)
      return true
    })
    for (const mesh of [this.sparks, this.debris]) {
      if (!mesh.count) continue
      mesh.instanceMatrix.needsUpdate = true
      mesh.instanceColor!.needsUpdate = true
    }
  }
  clear() {
    this.motion.clear()
    for (const m of this.marks) {
      m.removeFromParent()
      m.geometry.dispose()
      ;(m.material as T.Material).dispose()
    }
    this.particles = []
    this.chips = []
    this.marks = []
    this.flash.intensity = this.firelight.intensity = this.shake = 0
  }
}
