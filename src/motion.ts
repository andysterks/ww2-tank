import * as T from 'three'
import { Batch, matte } from './mesh.ts'
import { height, offset, clamp, type Point } from './data.ts'
import type { Effect } from './sim.ts'
import { timber } from './scenery.ts'
import { soldier } from './vehicles.ts'

function piece(fn: (b: Batch) => void) {
  const b = new Batch()
  fn(b)
  return b.geo()
}
const stump = piece((b) => timber(b, true)),
  trunk = piece((b) => timber(b, false))
const man = piece((b) => soldier(b, 0, 0, false))
const wing = piece((b) => {
  b.tri([0, 0, -0.12], [0.53, 0.015, 0.11], [0.27, 0, 0.13], 0x23282a)
  b.tri([0, 0, -0.12], [0.27, 0, 0.13], [0, 0, 0.09], 0x2c2721)
  b.tri([0.53, 0.015, 0.11], [0.46, 0.03, -0.038], [0.18, 0, 0.08], 0x151b1b)
})
const body = piece((b) => {
  b.rock(0x151b18, 0, 0, 0, 0.069, 0.081, 0.198)
  b.rock(0x252622, 0, 0.048, -0.17, 0.067, 0.072, 0.095)
  b.tri([0, 0, 0], [-0.108, 0.03, 0.28], [0.114, 0.03, 0.29], 0x2c231a)
})

type Actor = {
  node: T.Object3D
  age: number
  duration: number
  step: (age: number) => void
  permanent?: boolean
}
export class Motion {
  group = new T.Group()
  private actors: Actor[] = []
  private quiet = 0
  private add(g: T.BufferGeometry, p: Point, scale = 1, yaw = 0) {
    const obj = new T.Mesh(g, matte)
    obj.castShadow = obj.receiveShadow = true
    obj.position.set(p.x, height(p.x, p.z), p.z)
    obj.rotation.y = -yaw
    obj.scale.setScalar(scale)
    this.group.add(obj)
    return obj
  }
  private scatter(p: Point, a: number) {
    if (this.quiet > 0) return
    this.quiet = 10
    const r = Math.random
    const from = offset(offset(p, a, 7), a - Math.PI / 2, 6)
    for (let i = 0; i < 8; i++) {
      const yaw = a + (r() - 0.62) * 1.54
      const pos = offset(from, r() * Math.PI * 2, 1 + r() * 4.34)
      const bird = this.add(body, pos, 0.75 + r() * 0.42, yaw)
      const left = new T.Mesh(wing, matte),
        right = new T.Mesh(wing, matte)
      left.scale.x = -1
      bird.add(left, right)
      const lift = 3.2 + r() * 3.1,
        velocity = 5 + r() * 3.62
      this.actors.push({
        node: bird,
        duration: 5,
        age: 0,
        step: (age) => {
          const t = Math.max(0, age - i * 0.036)
          const q = offset(pos, yaw, t * velocity)
          bird.position.set(q.x, lift + 4.53 * Math.sqrt(t) + t * 0.47, q.z)
          right.rotation.z = Math.sin(t * 24 + i) * 0.83 + 0.17
          left.rotation.z = -right.rotation.z
          bird.rotation.x = 0.52 * Math.exp(-t * 1.37)
        },
      })
    }
  }
  event(e: Effect) {
    const a = e.yaw ?? 0
    if (e.type === 'fire' && !e.enemy) this.scatter(e, a)
    if (e.type === 'fall') {
      const scale = e.size ?? 1
      this.add(stump, e, scale)
      const log = this.add(trunk, e, scale, a)
      const end = offset(e, a, scale * 5.6)
      const slope = Math.atan((height(end.x, end.z) - log.position.y) / (scale * 5.6))
      this.actors.push({
        node: log,
        age: 0,
        duration: 1.26,
        permanent: true,
        step: (t) => {
          const progress = clamp(t * 1.27)
          const bounce =
            t < 0.79 ? 0 : 0.148 * Math.abs(Math.sin((t - 0.79) * 13.37)) * Math.exp(-5 * (t - 0.79))
          log.rotation.set((1 - progress * progress) * 1.36 + slope + bounce, -a, 0, 'YXZ')
          log.position.y = height(e.x, e.z) + 0.076 + 0.395 * (1 - progress)
        },
      })
    }
    if (e.type === 'bail') {
      for (const sign of [-1, 1]) {
        const yaw = a + sign * 1.88
        const start = offset(e, yaw, 1.71)
        const person = this.add(man, start, 0.96, yaw)
        this.actors.push({
          node: person,
          age: 0,
          duration: 2.82,
          step: (t) => {
            const q = offset(start, yaw, t * 3.86)
            person.position.set(
              q.x,
              height(q.x, q.z) + 0.14 * Math.abs(Math.sin(t * 12)) + 0.88 * clamp(1 - t * 3),
              q.z
            )
            person.rotation.z = 0.117 * Math.sin(t * 12)
            person.rotation.x = -0.19
            person.scale.setScalar(0.96 * clamp(4.1 * (2.82 - t)))
          },
        })
      }
    }
  }
  update(dt: number) {
    this.quiet -= dt
    this.actors = this.actors.filter((o) => {
      o.age += dt
      o.step(Math.min(o.age, o.duration))
      if (o.age < o.duration) return true
      if (!o.permanent) o.node.removeFromParent()
      return false
    })
  }
  clear() {
    this.group.clear()
    this.actors = []
    this.quiet = 0
  }
}
