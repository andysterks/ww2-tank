import * as T from 'three'
import { clamp, height, offset, roster, type Point, type Allied } from './data.ts'
import type { Battle, Unit } from './sim.ts'
import { bodyRadius, soldierPosition, torsoHeight } from './infantry.ts'
import type { Prop } from './world.ts'
import { propGeometry, groundChunk, flourish } from './forest.ts'
import { vehicle } from './vehicles.ts'
import { horizon, Optics } from './optics.ts'
import { Fleet, slope } from './fleet.ts'
import { Ground } from './ground.ts'
import { Weather } from './weather.ts'
import { Effects, softSpot } from './effects.ts'
const v = new T.Vector3(),
  dummy = new T.Object3D()
// Keep the road clear of the touch minimap on nearly square foldable displays.
const startYaw = (aspect: number) => (aspect < 0.68 ? 0.15 : aspect < 1.45 ? 0.34 : 0.58)
export const defaults = () => ({ yaw: startYaw(innerWidth / innerHeight), pitch: 0.71, zoom: 42 })
export class View {
  scene = new T.Scene()
  optics?: Optics
  private skyline = horizon()
  camera = new T.PerspectiveCamera(34, 1, 0.35, 122)
  renderer: T.WebGLRenderer
  private software: boolean
  private frameFence: WebGLSync | null = null
  sun = new T.DirectionalLight(0xffe6bb, 3.38)
  fx = new Effects()
  weather = new Weather(this.scene)
  terrain: Ground
  light = new T.HemisphereLight(0xd7edff, 0x988965, 1.39)
  detail = !matchMedia('(pointer: coarse)').matches
  private season?: boolean
  rig = defaults()
  fleet: Fleet
  private frustum = new T.Frustum()
  private projection = new T.Matrix4()
  private sphere = new T.Sphere()
  props = new Map<string, T.InstancedMesh>()
  shadows = new T.InstancedMesh(
    new T.PlaneGeometry(1, 1).rotateX(-Math.PI / 2),
    new T.MeshBasicMaterial({
      map: softSpot,
      transparent: true,
      depthWrite: false,
      color: 0x130e00,
      opacity: 0.65,
    }),
    2300
  )
  shots = new T.InstancedMesh(
    new T.SphereGeometry(1, 8, 6),
    new T.MeshBasicMaterial({ color: 0xffe37e }),
    32
  )
  chunks = new Map<string, T.Mesh>()
  width = 0
  screenH = 0
  ray = new T.Raycaster()
  focus = new T.Vector3()
  art = new Map<Allied, string>()
  ready = false
  constructor(canvas: HTMLCanvasElement, game: Battle) {
    this.renderer = new T.WebGLRenderer({
      canvas,
      antialias: true,
      alpha: true,
      powerPreference: 'high-performance',
    })
    // A software WebGL implementation must rasterize the forest on the CPU.
    // Keep the same camera, cover and vehicles, but use the existing low-poly
    // foliage and contact shadows instead of a second full shadow pass.
    const gl = this.renderer.getContext()
    const debug = gl.getExtension('WEBGL_debug_renderer_info')
    this.software =
      !!debug &&
      /swiftshader|llvmpipe|software rasterizer|microsoft basic render/i.test(
        gl.getParameter(debug.UNMASKED_RENDERER_WEBGL)
      )
    this.renderer.shadowMap.enabled = !this.software
    this.renderer.shadowMap.type = T.PCFShadowMap
    this.scene.background = new T.Color(0xb1c0a0)
    this.scene.fog = new T.Fog(0xb1c0a0, 40, 82)
    this.terrain = new Ground(this.scene, game)
    this.sun.position.set(-23, 31, -18)
    this.sun.castShadow = !this.software
    const res = matchMedia('(pointer: coarse)').matches ? 1024 : 2048
    this.sun.shadow.mapSize.set(res, res)
    Object.assign(this.sun.shadow.camera, {
      left: -30,
      right: 30,
      top: 30,
      bottom: -30,
      near: 0.5,
      far: 94,
    })
    this.sun.shadow.normalBias = 0.036
    this.sun.shadow.bias = -0.00025
    this.sun.shadow.radius = 2.4
    this.scene.add(
      this.light,
      this.skyline,
      this.sun,
      this.sun.target,
      this.fx.group,
      flourish().mesh(this.weather.scenery),
      this.shadows,
      this.shots
    )
    this.shots.frustumCulled = this.shadows.frustumCulled = false
    const counts = new Map<string, number>()
    for (const o of game.props.items) {
      const key = o.kind + o.variant
      counts.set(key, (counts.get(key) ?? 0) + 1)
      if (o.kind === 'cabin') counts.set('ruin0', (counts.get('ruin0') ?? 0) + 1)
    }
    for (const o of game.props.items) {
      const key = o.kind + o.variant
      if (this.props.has(key)) continue
      const plant = ['pine', 'oak', 'bush'].includes(o.kind)
      for (const far of plant ? [false, true] : [false]) {
        const g = propGeometry(o.kind, o.variant, far),
          count = counts.get(key)!
        g.setAttribute('reveal', new T.InstancedBufferAttribute(new Float32Array(count), 1))
        const sway = Number(plant)
        g.setAttribute('sway', new T.InstancedBufferAttribute(new Float32Array(count).fill(sway), 1))
        const inst = new T.InstancedMesh(g, this.weather.canopy, count)
        inst.castShadow = inst.receiveShadow = true
        inst.frustumCulled = false
        this.scene.add(inst)
        this.props.set(far ? key + '-far' : key, inst)
      }
    }
    this.fleet = new Fleet(this.scene, game)
    this.resize()
  }
  preview() {
    if (this.art.size) return
    const scene = new T.Scene(),
      camera = new T.PerspectiveCamera(26, 2.14, 0.1, 62)
    const key = new T.DirectionalLight(0xffeaca, 3.21)
    key.position.set(3, 7, -4)
    const rim = new T.DirectionalLight(0xfff1d6, 2.3)
    rim.position.set(-3, 3, 6)
    scene.add(key, rim, new T.HemisphereLight(0xf1f7ff, 0xb1a47c, 1.79))
    camera.position.set(8.2, 5.09, -5.46)
    camera.lookAt(0, 1.28, -0.14)
    this.renderer.setPixelRatio(1)
    this.renderer.setSize(700, 327, false)
    for (const k of roster) {
      const o = vehicle(k)
      scene.add(o.root)
      o.turret.rotation.y = -0.17
      this.renderer.render(scene, camera)
      this.art.set(k, this.renderer.domElement.toDataURL())
      scene.remove(o.root)
      o.dispose()
    }
    this.resize()
  }
  reset(game: Battle) {
    this.fleet.dispose()
    this.fx.clear()
    this.terrain.reset(game)
    this.fleet = new Fleet(this.scene, game)
    this.rig = defaults()
    this.optics = undefined
    this.resize()
    this.ready = false
  }
  setDetail(on: boolean) {
    if (this.detail !== on) {
      for (const obj of this.chunks.values()) {
        obj.geometry.dispose()
        obj.removeFromParent()
      }
      this.chunks.clear()
    }
    this.detail = on
    this.resize()
    const res = on ? 2048 : 1024
    if (this.sun.shadow.mapSize.x !== res) {
      this.sun.shadow.mapSize.set(res, res)
      this.sun.shadow.map?.dispose()
      this.sun.shadow.map = null
      this.sun.shadow.needsUpdate = true
    }
  }
  resize() {
    if (this.screenH && this.rig.yaw === startYaw(this.width / this.screenH)) this.rig.yaw = defaults().yaw
    this.width = window.innerWidth
    this.screenH = window.innerHeight
    const quality = this.software ? (this.detail ? 480000 : 270000) : this.detail ? 3000000 : 1280000
    this.renderer.setPixelRatio(
      Math.min(devicePixelRatio, 1.6, Math.sqrt(quality / (this.width * this.screenH)))
    )
    this.renderer.setSize(this.width, this.screenH, false)
    this.camera.aspect = this.width / this.screenH
    this.camera.near = this.optics ? 0.06 : 0.35
    this.camera.fov = this.camera.aspect < 0.68 ? 48 : this.camera.aspect < 1.45 ? 40 : 34
    this.camera.updateProjectionMatrix()
  }
  project(p: Point, y = 0) {
    v.set(p.x, height(p.x, p.z) + y, p.z).project(this.camera)
    return {
      x: ((v.x + 1) * this.width) / 2,
      y: ((1 - v.y) * this.screenH) / 2,
      on: Math.abs(v.x) < 1 && Math.abs(v.y) < 1 && Math.abs(v.z) < 1,
    }
  }
  aim(x: number, y: number, game: Battle): { target: Point; high: boolean; precise?: boolean } {
    let best = 1,
      target: Unit | undefined,
      high = false
    for (const u of game.enemies) {
      if (!u.spotted || !u.hp) continue
      const top = this.project(u, u.model === 'squad' ? 1.05 : 1.56)
      const edge = this.project(offset(u, -this.rig.yaw + Math.PI / 2, u.radius * 1.33), 1.56)
      const d = Math.hypot(x - top.x, y - top.y) / Math.max(26, Math.abs(edge.x - top.x))
      if (d < best && top.on) {
        target = u
        best = d
        high = y < top.y - 4
      }
    }
    if (target && !target.squad) return { target, high }
    if (target && game.ammo === 'HE') return { target, high: false }
    this.ray.setFromCamera(new T.Vector2((x / this.width) * 2 - 1, 1 - (y / this.screenH) * 2), this.camera)
    const ray = this.ray.ray
    if (target?.squad) {
      // AP gets no squad-wide aim assist. Only the silhouette under the
      // cursor counts, and a moving soldier can still outrun the actual shot.
      const s = target.squad
      for (let i = 0; i < 2; i++) {
        if (!(s.members & (1 << i))) continue
        const q = soldierPosition(target, i)
        const base = height(q.x, q.z)
        const feet = new T.Vector3(q.x, base + 0.22, q.z)
        const head = new T.Vector3(q.x, base + 1.55 - s.crouch * 0.59, q.z)
        if (ray.distanceSqToSegment(feet, head) <= bodyRadius ** 2)
          return { target: q, high: false, precise: true }
      }
      const y0 = height(target.x, target.z) + torsoHeight(s)
      ray.at((y0 - ray.origin.y) / ray.direction.y, v)
      return { target: { x: v.x, z: v.z }, high: false, precise: true }
    }
    let y0 = 0
    for (let i = 0; i < 4; i++) {
      ray.at((y0 - ray.origin.y) / ray.direction.y, v)
      y0 = height(v.x, v.z)
    }
    return { target: { x: v.x, z: v.z }, high: false }
  }
  visibility = new WeakMap<Prop, number>()
  scenery(game: Battle, dt: number) {
    const p = game.focus
    for (const inst of this.props.values()) inst.count = 0
    this.shadows.count = 0
    const yaw = this.rig.yaw,
      pitch = this.rig.pitch
    const cx = Math.sin(yaw),
      cz = Math.cos(yaw)
    this.frustum.setFromProjectionMatrix(
      this.projection.multiplyMatrices(this.camera.projectionMatrix, this.camera.matrixWorldInverse)
    )
    const detailRange = this.software
      ? this.detail
        ? 12
        : 6
      : this.detail
        ? Math.max(25, 57 - this.rig.zoom * 0.54)
        : Math.max(13, 33 - this.rig.zoom * 0.32)
    const nearby = game.enemies
      .filter((u) => u.spotted && u.hp)
      .concat(game.players.filter((u) => !u.departed))
    for (const o of game.props.near(p, 64)) {
      if (o.broken || o.kind === 'wreck') continue
      const dx = o.x - p.x,
        dz = o.z - p.z,
        depth = dx * cx + dz * cz
      const d2 = dx * dx + dz * dz
      if ((!this.optics && depth > 31) || d2 > 63 * 63) continue
      const tree = o.kind === 'pine' || o.kind === 'oak'
      const plant = tree || o.kind === 'bush'
      const y = height(o.x, o.z)
      const s = this.sphere
      const tall = tree ? (o.kind === 'oak' ? 4.36 : 5.86) : o.kind === 'cabin' || o.kind === 'ruin' ? 3 : 1
      s.center.set(o.x, y + tall * o.scale, o.z)
      s.radius = tree ? o.scale * 6.8 : Math.max(1.89, o.radius * 1.62)
      const onScreen = this.frustum.intersectsSphere(s)
      if (!onScreen) {
        if (this.software) continue
        if (d2 > 35 * 35 || (!tree && o.kind !== 'cabin' && o.kind !== 'ruin')) continue
        // Retain off-camera crowns whose shadows can still reach the view.
        s.center.set(o.x + tall * o.scale * 0.99, y, o.z + tall * o.scale * 0.89)
        if (!this.frustum.intersectsSphere(s)) continue
      }
      const far = plant && (!onScreen || d2 > detailRange * detailRange)
      let fade = 0
      const large =
        o.kind === 'pine' ||
        o.kind === 'oak' ||
        o.kind === 'cabin' ||
        o.kind === 'ruin' ||
        o.kind === 'post'
      if (large && !this.optics) {
        const h = o.kind === 'pine' ? 11.8 : o.kind === 'oak' ? 8.5 : 6.8
        const w =
          o.kind === 'oak'
            ? 3.88
            : o.kind === 'cabin' || o.kind === 'ruin'
              ? 4.62
              : o.kind === 'post'
                ? 0.3
                : 2.39
        // Open a gap in the canopy along the sightline to each tank.
        for (const u of nearby) {
          const x = o.x - u.x,
            z = o.z - u.z,
            d = x * cx + z * cz,
            r = Math.abs(x * cz - z * cx)
          if (d < -1.15 || d > 34 || r > w * o.scale + 3) continue
          const gap = u === p ? 1.93 : 0.98
          if (
            r < w * o.scale + gap &&
            d > -0.49 &&
            (d - gap) * Math.tan(pitch) < h * o.scale + (u === p ? 1.8 : -0.4)
          )
            fade = 1
        }
        const old = this.visibility.get(o)
        if (old !== undefined && old !== fade) {
          fade = old + clamp(fade - old, -dt * 5, dt * 5)
        }
      }
      this.visibility.set(o, fade)
      dummy.position.set(o.x, y - 0.08, o.z)
      dummy.rotation.set(0, o.yaw, 0)
      dummy.scale.setScalar(o.scale)
      dummy.updateMatrix()
      const inst = this.props.get(o.kind + o.variant + (far ? '-far' : ''))!
      inst.geometry.getAttribute('reveal').setX(inst.count, fade)
      inst.setMatrixAt(inst.count++, dummy.matrix)
      if (!onScreen) continue
      const size = o.kind === 'cabin' ? 10 : o.kind === 'post' ? 1.43 : large ? 6.84 : o.radius * 4.49
      dummy.position.y = y + 0.074
      dummy.scale.set(size, 1, size)
      slope(dummy, o, 0)
      dummy.updateMatrix()
      this.shadows.setMatrixAt(this.shadows.count++, dummy.matrix)
    }
    for (const x of this.props.values()) {
      x.visible = !!x.count
      if (!x.count) continue
      x.instanceMatrix.needsUpdate = true
      x.geometry.getAttribute('reveal').needsUpdate = true
    }
    this.shadows.instanceMatrix.needsUpdate = true
    if (this.software && !this.detail && !this.optics) return
    for (const obj of this.chunks.values()) obj.visible = false
    const ix = Math.floor(p.x / 16),
      iz = Math.floor(p.z / 16)
    for (let i = ix - 3; i <= ix + 3; i++)
      for (let j = iz - 3; j <= iz + 3; j++) {
        const x = i * 16,
          z = j * 16,
          dx = x + 8 - p.x,
          dz = z + 8 - p.z
        if (dx * dx + dz * dz > (this.software ? 18 : this.detail ? 45 : 34) ** 2 || dx * cx + dz * cz > 27)
          continue
        this.sphere.center.set(x + 8, 1, z + 8)
        this.sphere.radius = 11.9
        if (!this.frustum.intersectsSphere(this.sphere)) continue
        const id = i + ':' + j
        let mesh = this.chunks.get(id)
        if (!mesh) {
          mesh = new T.Mesh(groundChunk(x, z, this.detail && !this.software), this.weather.grass)
          mesh.receiveShadow = true
          this.chunks.set(id, mesh)
          this.scene.add(mesh)
        }
        mesh.visible = true
      }
    if (this.chunks.size > 49)
      for (const [id, o] of this.chunks)
        if (!o.visible) {
          o.geometry.dispose()
          o.removeFromParent()
          this.chunks.delete(id)
        }
  }
  update(game: Battle, dt: number) {
    const p = game.focus,
      { yaw, pitch, zoom } = this.rig
    const y = height(p.x, p.z),
      cx = Math.sin(yaw),
      cz = Math.cos(yaw)
    // Bring the hull toward center when zoomed in or pitched almost vertically.
    const lead =
      zoom * 0.115 * (0.25 + 0.75 * clamp((zoom - 21) / 15)) * (1 - 0.37 * clamp((pitch - 0.82) / 0.66))
    const target = v.set(p.x - cx * lead, y + 0.74, p.z - cz * lead)
    const fog = this.scene.fog as T.Fog
    if (this.season !== game.winter) {
      this.season = game.winter
      const cold = game.winter
      fog.color.set(cold ? 0xd1e0e6 : 0xbcc4a1)
      this.scene.background = fog.color.clone()
      this.sun.color.set(cold ? 0xfff1dc : 0xffe2b1)
      this.sun.intensity = cold ? 2.44 : 3.46
      this.light.color.set(cold ? 0xcbe1ff : 0xd5edff)
      this.light.groundColor.set(cold ? 0x95a2ad : 0xa08463)
      this.light.intensity = cold ? 1.91 : 1.56
    }
    this.skyline.visible = !!this.optics
    if (this.optics) {
      this.optics.mount(this.camera, game, dt, this.fx.shake)
      this.rig.yaw = -this.optics.yaw
      this.skyline.position.copy(this.camera.position)
      this.skyline.material.uniforms.winter.value = Number(game.winter)
      fog.near = game.winter ? 9 : 14
      fog.far = game.winter ? 51 : 61
    } else {
      fog.near = zoom + (game.winter ? 0 : 2)
      fog.far = zoom + (game.winter ? 39 : 45)
      this.focus.lerp(target, this.ready ? 1 - Math.exp(-dt * 12) : 1)
      this.ready = true
      this.camera.position
        .set(cx * Math.cos(pitch) * zoom, Math.sin(pitch) * zoom, cz * Math.cos(pitch) * zoom)
        .add(this.focus)
      this.camera.position.x += this.fx.shake * (Math.random() - 0.5)
      this.camera.position.y += this.fx.shake * (Math.random() - 0.5)
      this.camera.lookAt(this.focus)
    }
    this.camera.updateMatrixWorld()
    this.sun.position.set(p.x - 23, 31, p.z - 18)
    this.sun.target.position.set(p.x, 0, p.z)
    this.fleet.update(game, dt)
    if (this.optics?.role === 'gunner') this.fleet.items.get(p)!.root.visible = false
    this.weather.update(game, dt, this.detail && !this.software)
    this.terrain.update(game, dt)
    this.scenery(game, dt)
    this.shots.count = 0
    for (const s of game.shots) {
      dummy.position.set(s.x, s.y0 + s.slope * s.traveled, s.z)
      dummy.rotation.set(0, -s.yaw, 0)
      dummy.scale.set(0.097, 0.097, 0.91)
      dummy.updateMatrix()
      this.shots.setMatrixAt(this.shots.count++, dummy.matrix)
    }
    this.shots.instanceMatrix.needsUpdate = true
    this.fx.update(dt, game)
    // Keep controls and networking responsive when CPU rendering falls behind.
    // Never enqueue a backlog of outdated battle scenes. A forced redraw
    // (switching tanks, resizing or opening a menu) still paints immediately.
    if (this.software) {
      const gl = this.renderer.getContext() as WebGL2RenderingContext
      if (this.frameFence) {
        if (dt && gl.clientWaitSync(this.frameFence, 0, 0) === gl.TIMEOUT_EXPIRED) return
        gl.deleteSync(this.frameFence)
      }
      this.renderer.render(this.scene, this.camera)
      this.frameFence = gl.fenceSync(gl.SYNC_GPU_COMMANDS_COMPLETE, 0)
      return
    }
    this.renderer.render(this.scene, this.camera)
  }
}
