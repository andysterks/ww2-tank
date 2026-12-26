import * as T from 'three'
import { height, offset, specs, clamp, delta, type Point } from './data.ts'
import type { Battle, Unit, Scar } from './sim.ts'
import { vehicle } from './vehicles.ts'
import { paint } from './mesh.ts'
import { shadow } from './effects.ts'

export function slope(obj: T.Object3D, p: Point, yaw: number) {
  const right = offset(p, yaw + Math.PI / 2, 0.89),
    left = offset(p, yaw - Math.PI / 2, 0.89)
  const front = offset(p, yaw, 1.45),
    back = offset(p, yaw, -1.45)
  obj.rotation.set(
    Math.atan((height(front.x, front.z) - height(back.x, back.z)) / 2.9),
    -yaw,
    Math.atan((height(right.x, right.z) - height(left.x, left.z)) / 1.78),
    'YXZ'
  )
}

type Vehicle = ReturnType<typeof vehicle>
const burnt = paint.clone()
burnt.color.set(0x52493f)
burnt.onBeforeCompile = paint.onBeforeCompile
const hole = new T.CircleGeometry(0.128, 10),
  scrape = new T.RingGeometry(0.113, 0.163, 10)
const charcoal = new T.MeshBasicMaterial({ color: 0x251f18, side: T.DoubleSide })
const steel = new T.MeshBasicMaterial({ color: 0xbeb897, side: T.DoubleSide })
const wheelTransform = new T.Matrix4(),
  ray = new T.Raycaster()

// Find the actual armor surface so marks stay fixed even on sloping plates
// and on the moving turret. Decals reuse their geometry across all vehicles.
function mark(o: Vehicle, s: Scar) {
  const mesh = s.high ? o.turret : o.hull
  mesh.updateWorldMatrix(true, false)
  const dir = new T.Vector3(Math.sin(s.yaw), 0, -Math.cos(s.yaw))
  const center = new T.Vector3(
    -dir.z * s.lateral * 0.98,
    s.high ? 0.42 : o.turret.position.y - 0.43,
    dir.x * s.lateral * 0.98
  )
  const origin = mesh.localToWorld(center.addScaledVector(dir, 6))
  ray.set(origin, dir.clone().transformDirection(mesh.matrixWorld).negate())
  const hit = ray.intersectObject(mesh, false)[0]
  if (!hit?.face) return
  const m = new T.Mesh(hole, charcoal)
  const normal = hit.face.normal.clone()
  if (normal.dot(dir) < 0) normal.negate()
  m.position.copy(mesh.worldToLocal(hit.point)).addScaledVector(normal, 0.016)
  m.quaternion.setFromUnitVectors(new T.Vector3(0, 0, 1), normal)
  m.scale.set(s.pierced ? 1 : 1.25, s.pierced ? 1 : 0.58, 1)
  m.add(new T.Mesh(scrape, steel))
  mesh.add(m)
  return m
}

class RunningGear {
  pitch = 0
  roll = 0
  pitchRate = 0
  rollRate = 0
  speed = 0
  yaw = 0
  spin = 0
  previousReload = 0
  marks = new Map<Scar, T.Mesh>()
  update(o: Vehicle, u: Unit, dt: number) {
    o.crew?.update(u)
    if (!o.wheels) return
    o.setTrack(u.trackSide)
    const { mesh, points, radius } = o.wheels
    const recoil = clamp(1 - (specs[u.model].reload - u.reload) * 4)
    o.gun.position.z = recoil * 0.41
    const yawDiff = delta(u.yaw, u.gun)
    if (u.reload > this.previousReload) {
      this.pitchRate -= 0.79 * Math.cos(yawDiff)
      this.rollRate += 0.65 * Math.sin(yawDiff)
    }
    this.previousReload = u.reload
    const a = dt > 0 ? clamp((u.speed - this.speed) / dt, -18, 15) : 0
    const steer = dt > 0 ? clamp(delta(this.yaw, u.yaw) / dt, -2, 2) : 0
    const travel = u.speed * dt
    this.spin -= travel / radius
    this.yaw = u.yaw
    this.speed = u.speed
    const pitch = 0.0032 * a + Math.sin(u.traveled * 1.8) * 0.00067 * Math.abs(u.speed)
    const roll = 0.0026 * u.speed * steer
    // Critically damped springs, sub-stepped for slow phone frames.
    for (let left = dt; left > 0; left -= 1 / 90) {
      const d = Math.min(1 / 90, left)
      this.pitchRate += (158 * (pitch - this.pitch) - 13 * this.pitchRate) * d
      this.rollRate += (156 * (roll - this.roll) - 14 * this.rollRate) * d
      this.pitch += this.pitchRate * d
      this.roll += this.rollRate * d
    }
    o.hull.rotation.x = this.pitch
    o.hull.rotation.z = this.roll - u.trackSide * 0.036
    o.mud.value = u.mud
    const base = height(u.x, u.z)
    for (let i = 0; i < points.length; i++) {
      const w = points[i]
      const p = offset(offset(u, u.yaw, -w.z), u.yaw + Math.PI * 0.5, w.x)
      const level = base + Math.sin(o.root.rotation.z) * w.x - Math.sin(o.root.rotation.x) * w.z
      const lift = clamp(height(p.x, p.z) - level, -0.117, 0.17)
      wheelTransform.makeRotationX(this.spin).setPosition(w.x, w.y + lift, w.z)
      mesh.setMatrixAt(i, wheelTransform)
    }
    mesh.instanceMatrix.needsUpdate = true
    for (const s of u.scars) {
      if (this.marks.has(s)) continue
      const m = mark(o, s)
      if (m) this.marks.set(s, m)
    }
    for (const [s, m] of this.marks)
      if (!u.scars.includes(s)) {
        m.removeFromParent()
        this.marks.delete(s)
      }
  }
}

export class Fleet {
  items = new Map<Unit, Vehicle>()
  private gear = new Map<Unit, RunningGear>()
  private shadows: T.Mesh[] = []
  private restore = new Map<Unit, () => void>()
  constructor(scene: T.Scene, game: Battle) {
    for (const u of [...game.players, ...game.enemies]) {
      const o = vehicle(u.model)
      this.items.set(u, o)
      const g = new RunningGear()
      g.yaw = u.yaw
      this.gear.set(u, g)
      const shade = shadow(u.radius * 2.61, 0.97, specs[u.model].length / specs[u.model].width)
      this.shadows.push(shade)
      shade.position.y = 0.075
      o.root.add(shade)
      scene.add(o.root)
    }
  }
  update(game: Battle, dt: number) {
    for (const [u, o] of this.items) {
      o.root.visible = !u.departed && (game.players.includes(u) || (u.hp ? u.spotted : u.model !== 'squad'))
      if (!o.root.visible) continue
      if (u.hp && this.restore.has(u)) {
        this.restore.get(u)!()
        this.restore.delete(u)
      }
      o.root.position.set(u.x, height(u.x, u.z) + 0.041, u.z)
      slope(o.root, u, u.yaw)
      o.turret.rotation.y = u.yaw - u.gun
      this.gear.get(u)!.update(o, u, dt)
      if (u === game.player && game.crew?.view === 'first' && u.hp) {
        // Elevate around the mantlet, including the barrel's rearward stroke.
        const tilt = (o.gun.rotation.x =
          game.crew.elevation -
          o.root.rotation.x * Math.cos(u.gun - u.yaw) -
          o.root.rotation.z * Math.sin(u.gun - u.yaw))
        const z = -1.05,
          y = 0.426
        o.gun.position.y = y * (1 - Math.cos(tilt)) + z * Math.sin(tilt)
        o.gun.position.z += z * (1 - Math.cos(tilt)) - y * Math.sin(tilt)
      }
      if (!u.hp) {
        if (!this.restore.has(u) && game.players.includes(u)) {
          const parts = [o.turret, o.gun, o.hull, o.tracks, ...(o.wheels ? [o.wheels.mesh] : [])]
          const paint = parts.map((x) => x.material)
          const top = o.turret.position.y
          this.restore.set(u, () => {
            parts.forEach((x, i) => (x.material = paint[i]))
            o.turret.position.y = top
            o.turret.rotation.z = o.gun.rotation.x = 0
          })
        }
        if (!u.abandoned) {
          o.turret.material = o.gun.material = o.hull.material = o.tracks.material = burnt
          if (o.wheels) o.wheels.mesh.material = burnt
        }
        o.gun.rotation.x = -0.15
        o.turret.rotation.z = u.cookoff ? 0.39 : 0.084
        o.turret.position.y += u.cookoff && u.wreck < 0.24 ? dt * 1.42 : 0
        o.root.position.y -= 0.09
      }
    }
  }
  dispose() {
    for (const o of this.items.values()) {
      o.root.removeFromParent()
      o.dispose()
    }
    for (const m of this.shadows) {
      m.geometry.dispose()
      ;(m.material as T.Material).dispose()
    }
  }
}
