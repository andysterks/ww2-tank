import * as T from 'three'
import { clamp, delta, height, offset } from './data.ts'
import type { Battle } from './sim.ts'
import {
  boreHeight,
  cupolaHeight,
  depression,
  elevationLimit,
  normalize,
  radians,
  type Aim,
  type Station,
} from './crew.ts'

// Personal optics. Looking around as commander or driver doesn't move
// the gun. Only the gunner sends requested traverse to the simulation.
export class Optics {
  readonly role: Station
  private zoomIndex = 0
  private levels: number[]
  private sway = 0
  private initialized = false
  private demand: Aim = { bearing: 0, elevation: 0 }
  yaw = 0
  pitch = 0
  constructor(role: Station) {
    this.role = role
    this.levels = role === 'driver' ? [1, 1.5] : role === 'gunner' ? [1, 2, 4] : [1, 3, 6]
  }
  get zoom() {
    return this.levels[this.zoomIndex]
  }
  get lay() {
    return this.demand
  }
  get sight() {
    return { bearing: normalize(this.yaw), elevation: this.pitch }
  }
  magnify(step = 0) {
    this.zoomIndex = step
      ? clamp(this.zoomIndex + step, 0, this.levels.length - 1)
      : (this.zoomIndex + 1) % this.levels.length
  }
  align(g: Battle, initial = false) {
    this.initialized = true
    const p = g.player
    this.demand =
      this.role === 'gunner'
        ? initial
          ? { bearing: delta(p.yaw, p.gun), elevation: g.crew!.elevation }
          : { bearing: 0, elevation: 0 }
        : this.role === 'commander'
          ? { bearing: normalize(p.yaw), elevation: -0.08 }
          : { bearing: 0, elevation: 0 }
  }
  point(aim: Aim) {
    this.initialized = true
    this.demand = {
      bearing: normalize(aim.bearing),
      elevation: clamp(aim.elevation, depression, elevationLimit),
    }
  }
  look(dx: number, dy: number) {
    const limit = this.role === 'driver' ? 0.82 : Math.PI
    const yaw = this.demand.bearing + dx / this.zoom
    this.demand = {
      bearing: this.role === 'driver' ? clamp(yaw, -limit, limit) : normalize(yaw),
      elevation: clamp(
        this.demand.elevation + dy / this.zoom,
        this.role === 'gunner' ? depression : this.role === 'driver' ? -0.24 : -0.73,
        this.role === 'gunner' ? elevationLimit : this.role === 'driver' ? 0.25 : 0.66
      ),
    }
  }
  mount(camera: T.PerspectiveCamera, g: Battle, dt: number, shock: number) {
    if (!this.initialized) this.align(g, true)
    const p = g.focus,
      driver = this.role === 'driver',
      gunner = this.role === 'gunner'
    const base = height(p.x, p.z)
    this.yaw = gunner ? p.gun : driver ? p.yaw + this.demand.bearing : this.demand.bearing
    this.pitch = gunner ? g.crew!.elevation : this.demand.elevation
    const fov = (gunner ? 42 : driver ? 57 : 61) * radians
    const scale = clamp(1.05 / camera.aspect, 1, 1.38)
    const field = (2 * Math.atan((Math.tan(fov / 2) * scale) / this.zoom)) / radians
    if (camera.near !== 0.06 || Math.abs(camera.fov - field) > 0.001) {
      camera.near = 0.06
      camera.fov = field
      camera.updateProjectionMatrix()
    }
    // The periscope is forward and to port. The sight and projectile
    // use the same vertical origin and line, including at high zoom.
    const eye = driver ? offset(offset(p, p.yaw, 1.67), p.yaw - Math.PI / 2, 0.52) : p
    const forward = offset(p, p.yaw, 1.45),
      rear = offset(p, p.yaw, -1.45)
    const grade = Math.atan((height(forward.x, forward.z) - height(rear.x, rear.z)) / 2.9)
    const side = offset(p, p.yaw + Math.PI / 2, 0.86),
      opposite = offset(p, p.yaw - Math.PI / 2, 0.86)
    const bank = Math.atan((height(side.x, side.z) - height(opposite.x, opposite.z)) / 1.72)
    const change = delta(p.yaw, this.yaw)
    const lift = driver ? 2.15 + grade * 1.67 - 0.52 * bank : gunner ? boreHeight : cupolaHeight
    const moving = clamp(Math.abs(p.speed) / 5)
    this.sway += (moving - this.sway) * (1 - Math.exp(-dt * 6))
    const bounce = (Math.sin(p.traveled * 2.4) + Math.sin(p.traveled * 5.4) * 0.34) * this.sway
    const shake = shock * (0.5 - Math.random())
    camera.position.set(eye.x, base + lift + (gunner ? 0 : 0.026 * bounce) + shake * 0.21, eye.z)
    const tilt = driver ? grade * Math.cos(change) + bank * Math.sin(change) - 0.058 : 0
    const roll = (bank * Math.cos(change) - grade * Math.sin(change)) * (driver ? 0.79 : gunner ? 0 : 0.2)
    camera.rotation.set(
      this.pitch + tilt + ((gunner ? 0 : 0.004 * bounce) + shake * 0.24) / this.zoom,
      -this.yaw,
      roll,
      'YXZ'
    )
  }
}

// A continuous distant tree line and morning sky beyond the playable forest.
// Fixed to the eye so the player never sees the edge of the ground plane.
export function horizon() {
  const mesh = new T.Mesh(
    new T.SphereGeometry(100, 48, 24),
    new T.ShaderMaterial({
      side: T.BackSide,
      depthWrite: false,
      uniforms: { winter: { value: 0 } },
      vertexShader: `
    varying vec3 direction;
    void main(){
      direction=position;
      gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);
    }`,
      fragmentShader: `
    varying vec3 direction;
    uniform float winter;
    float hash(vec2 p){return fract(sin(dot(p,vec2(172.1,71.7)))*4316.937);}
    float grain(vec2 p){
      vec2 i=floor(p),t=fract(p);t=t*t*(3.-2.*t);
      return mix(mix(hash(i),hash(i+vec2(1,0)),t.x),mix(hash(i+vec2(0,1)),hash(i+1.),t.x),t.y);
    }
    void main(){
      vec3 d=normalize(direction);
      vec3 haze=mix(vec3(.62,.66,.49),vec3(.7,.78,.83),winter);
      vec3 blue=mix(vec3(.14,.36,.52),vec3(.28,.45,.64),winter);
      vec3 sky=mix(haze,blue,smoothstep(.01,.7,d.y));
      vec2 uv=d.xz/max(.09,d.y);
      float clouds=grain(uv*1.39)*.6+grain(uv*3.)*.26+grain(uv*9.4)*.14;
      sky=mix(sky,vec3(.99,.95,.85),smoothstep(.49,.8,clouds)*smoothstep(.02,.36,d.y)*.75);
      float sun=max(0.,dot(d,normalize(vec3(-.74,.58,-.69))));
      sky+=vec3(1.,.8,.45)*(pow(sun,18.)*.32+pow(sun,255.)*.7+smoothstep(.9991,.99945,sun)*1.8);
      float ridge=grain(d.xz*8.)*.067+grain(d.xz*30.)*.014+grain(d.xz*266.)*.019;
      sky=mix(mix(vec3(.21,.29,.24),vec3(.37,.46,.5),winter),sky,smoothstep(ridge-.006,ridge+.009,d.y));
      sky=mix(haze,sky,smoothstep(-.085,.066,d.y));
      gl_FragColor=vec4(sky,1.);
      #include <colorspace_fragment>
    }`,
    })
  )
  mesh.renderOrder = -2
  mesh.frustumCulled = false
  mesh.visible = false
  return mesh
}
